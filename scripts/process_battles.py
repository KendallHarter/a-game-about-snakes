import yaml
import sys
import os
import re
from typing import Optional, TypeAlias, Literal, Union

from common import AI_COMMAND_LIST, SKILL_SIZE

if len(sys.argv) != 3:
   sys.exit(f'Usage:\n{sys.argv[0]} assets_directory output_file')

assets_dir = sys.argv[1]
output_file = sys.argv[2]

with open(f'{assets_dir}/enemies.yaml') as f:
   enemies = yaml.safe_load(f)

with open(f'{assets_dir}/battles.yaml') as f:
   battles = yaml.safe_load(f)

with open(f'{assets_dir}/skills.yaml') as f:
   skills = yaml.safe_load(f)

skill_names = []

for name in skills.keys():
   skill_names.append(name)

STAT_ORDER = ('max_hp', 'max_mp', 'attack', 'defense', 'm_attack', 'm_defense', 'accuracy', 'evasion', 'speed')

STATS = ('cur_hp', 'cur_mp', *STAT_ORDER)

VALID_TARGETS = ('self', 'random_enemy', 'random_player', 'random')

def command_name_to_index(name: str):
   for i, (command_name, *_) in enumerate(AI_COMMAND_LIST):
      if name == command_name:
         return i
   assert False, f"Invalid command {name}"

'''
AI grammar:
stat = <value in STATS> ;

skill_name = <valid skill name> ;

math_op = "/" | "*" | "+" | "-" ;

math_expression = stat math_op int ;

valid_target = "self" | "random_enemy" | "random_player" ;

set_target = "set_target" valid_target skill_name ";" ;

use_skill = "use_skill" skill_name ";" ;

display_text = "display_text" "\"" text "\"" ";" ;

command = set_target | use_skill | display_text | if_percent | if_else_percent ;

if_branch = "{" command* "}" ;

if_percent = "if_percent" int if_branch ;

if_else_percent = "if_else_percent" int if_branch "else" if_branch ;

if_stat_less = "if_stat_less" stat int if_branch ;

if_else_stat_less = "if_else_stat_less" stat int if_branch "else" if_branch ;

if_hp_percent_less = "if_hp_percent_less" int if_branch ;

if_else_hp_percent_less = "if_else_hp_percent_less" int if_branch "else" if_branch ;

ai_script = command*
'''
def process_ai(full_ai: str, f):
   text_re = re.compile('[_a-zA-Z]+')
   quoted_text_re = re.compile('"[^"]*"')
   number_re = re.compile('[0-9]+')
   semi_colon_re = re.compile(';')
   left_brace_re = re.compile('{')
   right_brace_re = re.compile('}')
   skipper_re = re.compile('\\s*')

   MATCHERS = (
      ('text', text_re),
      ('quoted_text', quoted_text_re),
      ('number_re', number_re),
      ('semi_colon_re', semi_colon_re),
      ('left_brace_re', left_brace_re),
      ('right_brace_re', right_brace_re),
   )

   # Symbol parsing
   def get_next_symbol(ai: str) -> tuple[Optional[tuple[str, str]], str]:
      skip = skipper_re.match(ai)
      if skip:
         ai = ai[skip.end():]
      for name, matcher in MATCHERS:
         symbol = matcher.match(ai)
         if symbol:
            symbol_str = ai[:symbol.end()]
            return ((name, symbol_str), ai[len(symbol_str):])
      return (None, ai)

   symbol_list: TypeAlias = list[tuple[str, str]]

   def accept(symbols: symbol_list, expected_symbol: str) -> Optional[tuple[symbol_list, str]]:
      if not symbols:
         return None
      ((symbol_name, symbol_data), *rest) = symbols
      if expected_symbol == symbol_name:
         return (rest, symbol_data)
      return None

   def expect(symbols: list[tuple[str, str]], expected_symbol: str) -> tuple[symbol_list, str]:
      accept_val = accept(symbols, expected_symbol)
      if accept_val:
         return accept_val
      assert False, f"Expected {expected_symbol}, got {symbols[0][0]}"

   # Parsing functions
   set_target_res: TypeAlias = tuple[Literal['set_target'], str, str]
   use_skill_res: TypeAlias = tuple[Literal['use_skill'], str]
   show_text_res: TypeAlias = tuple[Literal['show_text'], str]
   if_percent_res: TypeAlias = tuple[Literal['if_percent'], int, list['command_res']]
   if_else_percent_res: TypeAlias = tuple[Literal['if_else_percent'], int, list['command_res'], list['command_res']]
   if_stat_less_res: TypeAlias = tuple[Literal['if_stat_less'], str, int, list['command_res']]
   if_else_stat_less_res: TypeAlias = tuple[Literal['if_else_stat_less'], str, int, list['command_res'], list['command_res']]
   if_hp_percent_less_res: TypeAlias = tuple[Literal['if_hp_percent_less'], int, list['command_res']]
   if_else_hp_percent_less_res: TypeAlias = tuple[Literal['if_else_hp_percent_less'], int, list['command_res'], list['command_res']]
   command_res: TypeAlias = tuple[Literal['command'], Union[
      set_target_res,
      use_skill_res,
      show_text_res,
      if_percent_res,
      if_else_percent_res,
      if_stat_less_res,
      if_else_stat_less_res,
      if_hp_percent_less_res,
      if_else_hp_percent_less_res]]

   commands_to_write = []

   # Writes the current command to commands_to_write, returning the length written
   def write_command(command: command_res, write_data=True) -> int:
      def append(data):
         if write_data:
            commands_to_write.append(data)

      match command[1]:
         case 'set_target', target, skill:
            match target:
               case 'self':
                  append(('set_target_to_self',))
                  return 1
               case 'random_enemy':
                  append(('set_target_to_random_enemy', skill))
               case 'random_player':
                  append(('set_target_to_random_player', skill))
               case 'random':
                  append(('set_target_to_random', skill))
            return 1 + SKILL_SIZE

         case 'use_skill', skill:
            append(('use_skill', skill))
            return 1 + SKILL_SIZE

         case 'show_text', text:
            append(('show_text', text))
            return 1 + 1 + len(text)

         case 'if_percent', percent, commands:
            true_len = sum(write_command(x, False) for x in commands)
            append(('if_rand_percent_else', percent, true_len))
            for x in commands:
               write_command(x, write_data)
            return 1 + 1 + 2 + true_len

         case 'if_else_percent', percent, true_commands, false_commands:
            true_len = sum(write_command(x, False) for x in true_commands)
            false_len = sum(write_command(x, False) for x in false_commands)
            # potentially add 3 because of the jump
            add_jump_amount = 0
            if false_len != 0:
               add_jump_amount = 3
            append(('if_rand_percent_else', percent, true_len + add_jump_amount))
            for x in true_commands:
               write_command(x, write_data)
            if false_len != 0:
               append(('jump', false_len))
            for x in false_commands:
               write_command(x, write_data)
            return 1 + 1 + 2 + true_len + add_jump_amount + false_len

         case 'if_stat_less', stat, value, commands:
            true_len = sum(write_command(x, False) for x in commands)
            append(('if_stat_less_else', stat, value, true_len))
            for x in commands:
               write_command(x, write_data)
            return 1 + 1 + 2 + 2 + true_len

         case 'if_else_stat_less', stat, value, true_commands, false_commands:
            true_len = sum(write_command(x, False) for x in true_commands)
            false_len = sum(write_command(x, False) for x in false_commands)
            # potentially add 3 because of the jump
            add_jump_amount = 0
            if false_len != 0:
               add_jump_amount = 3
            append(('if_stat_less_else', stat, value, true_len + add_jump_amount))
            for x in true_commands:
               write_command(x, write_data)
            if false_len != 0:
               append(('jump', false_len))
            for x in false_commands:
               write_command(x, write_data)
            return 1 + 1 + 2 + 2 + true_len + add_jump_amount + false_len

         case 'if_hp_percent_less', percent, commands:
            true_len = sum(write_command(x, False) for x in commands)
            append(('if_hp_percent_less_else', percent, true_len))
            for x in commands:
               write_command(x, write_data)
            return 1 + 1 + 2 + true_len

         case 'if_else_hp_percent_less', percent, true_commands, false_commands:
            true_len = sum(write_command(x, False) for x in true_commands)
            false_len = sum(write_command(x, False) for x in false_commands)
            # potentially add 3 because of the jump
            add_jump_amount = 0
            if false_len != 0:
               add_jump_amount = 3
            append(('if_hp_percent_less_else', percent, true_len + add_jump_amount))
            for x in true_commands:
               write_command(x, write_data)
            if false_len != 0:
               append(('jump', false_len))
            for x in false_commands:
               write_command(x, write_data)
            return 1 + 1 + 2 + true_len + add_jump_amount + false_len


         case _:
            assert False, f'Invalid command {command} generated somehow'

   def process_set_target(symbols: symbol_list) -> Optional[tuple[symbol_list, set_target_res]]:
      result = accept(symbols, 'text')
      if not result or result[1] != 'set_target':
         return None
      rest, _ = result
      rest, target = expect(rest, 'text')
      assert target in VALID_TARGETS
      rest, skill = expect(rest, 'text')
      assert skill in skill_names
      rest, _ = expect(rest, 'semi_colon_re')
      return (rest, ('set_target', target, skill))

   def process_use_skill(symbols: symbol_list) -> Optional[tuple[symbol_list, use_skill_res]]:
      result = accept(symbols, 'text')
      if not result or result[1] != 'use_skill':
         return None
      rest, _ = result
      rest, skill = expect(rest, 'text')
      assert skill in skill_names
      rest, _ = expect(rest, 'semi_colon_re')
      return (rest, ('use_skill', skill))

   def process_display_text(symbols: symbol_list) -> Optional[tuple[symbol_list, show_text_res]]:
      result = accept(symbols, 'text')
      if not result or result[1] != 'display_text':
         return None
      rest, _ = result
      rest, text = expect(rest, 'quoted_text')
      rest, _ = expect(rest, 'semi_colon_re')
      # Remove the quotes on either side
      return (rest, ('show_text', text[1:-1]))

   def process_command(symbols: symbol_list) -> Optional[tuple[symbol_list, command_res]]:
      PARSE_FUNCS = (
         process_set_target,
         process_use_skill,
         process_display_text,
         process_if_percent,
         process_if_else_percent,
         process_if_stat_less,
         process_if_else_stat_less,
         process_if_hp_percent_less,
         process_if_else_hp_percent_less,
      )
      for func in PARSE_FUNCS:
         if res := func(symbols):
            return (res[0], ('command', res[1]))
      return None

   def process_if_branch(symbols: symbol_list) -> tuple[symbol_list, list[command_res]]:
      rest, _ = expect(symbols, 'left_brace_re')
      command_list: list[command_res] = []
      while result := process_command(rest):
         rest, command = result
         command_list.append(command)
      rest, _ = expect(rest, 'right_brace_re')
      return (rest, command_list)

   def process_if_percent(symbols: symbol_list) -> Optional[tuple[symbol_list, if_percent_res]]:
      result = accept(symbols, 'text')
      if not result or result[1] != 'if_percent':
         return None
      rest, _ = result
      rest, percent = expect(rest, 'number_re')
      percent = int(percent)
      rest, command_list = process_if_branch(rest)
      return (rest, ('if_percent', percent, command_list))

   def process_if_else_percent(symbols: symbol_list) -> Optional[tuple[symbol_list, if_else_percent_res]]:
      result = accept(symbols, 'text')
      if not result or result[1] != 'if_else_percent':
         return None
      rest, _ = result
      rest, percent = expect(rest, 'number_re')
      percent = int(percent)
      rest, command_list_true = process_if_branch(rest)
      rest, else_text = expect(rest, 'text')
      assert else_text == 'else'
      rest, command_list_false = process_if_branch(rest)
      return (rest, ('if_else_percent', percent, command_list_true, command_list_false))

   def process_if_stat_less(symbols: symbol_list) -> Optional[tuple[symbol_list, if_stat_less_res]]:
      result = accept(symbols, 'text')
      if not result or result[1] != 'if_stat_less':
         return None
      rest, _ = result
      rest, stat = expect(rest, 'text')
      assert stat in STATS, f'Invalid stat {stat}'
      rest, stat_value = expect(rest, 'number_re')
      rest, command_list = process_if_branch(rest)
      return (rest, ('if_stat_less', stat, int(stat_value), command_list))

   def process_if_else_stat_less(symbols: symbol_list) -> Optional[tuple[symbol_list, if_else_stat_less_res]]:
      result = accept(symbols, 'text')
      if not result or result[1] != 'if_else_stat_less':
         return None
      rest, _ = result
      rest, stat = expect(rest, 'text')
      assert stat in STATS, f'Invalid stat {stat}'
      rest, stat_value = expect(rest, 'number_re')
      rest, true_list = process_if_branch(rest)
      rest, else_text = expect(rest, 'text')
      assert else_text == 'else'
      rest, false_list = process_if_branch(rest)
      return (rest, ('if_else_stat_less', stat, int(stat_value), true_list, false_list))

   def process_if_hp_percent_less(symbols: symbol_list) -> Optional[tuple[symbol_list, if_hp_percent_less_res]]:
      result = accept(symbols, 'text')
      if not result or result[1] != 'if_hp_percent_less':
         return None
      rest, _ = result
      rest, percent = expect(rest, 'number_re')
      percent = int(percent)
      rest, command_list = process_if_branch(rest)
      return (rest, ('if_hp_percent_less', percent, command_list))

   def process_if_else_hp_percent_less(symbols: symbol_list) -> Optional[tuple[symbol_list, if_else_hp_percent_less_res]]:
      result = accept(symbols, 'text')
      if not result or result[1] != 'if_else_hp_percent_less':
         return None
      rest, _ = result
      rest, percent = expect(rest, 'number_re')
      percent = int(percent)
      rest, true_list = process_if_branch(rest)
      rest, else_text = expect(rest, 'text')
      assert else_text == 'else'
      rest, false_list = process_if_branch(rest)
      return (rest, ('if_else_hp_percent_less', percent, true_list, false_list))

   def process_ai(symbols: symbol_list) -> list[command_res]:
      rest = symbols
      command_list = []
      while result := process_command(rest):
         rest, command = result
         command_list.append(command)
      assert len(rest) == 0
      return command_list

   # Turn text into symbols
   rest = full_ai
   symbols = []
   while True:
      (symbol, rest) = get_next_symbol(rest)
      if not symbol:
         break
      symbols.append(symbol)

   commands = process_ai(symbols)
   for command in commands:
      write_command(command)

   raw_ai = []
   for command in commands_to_write:
      index = command_name_to_index(command[0])
      _, *all_arg_info = AI_COMMAND_LIST[index]
      raw_ai.append(index)
      for arg_info, arg in zip(all_arg_info, command[1:]):
         if arg_info == 1 and type(arg) is str:
            raw_ai.append(len(arg))
            for c in arg:
               raw_ai.append(ord(c))
         else:
            match arg_info:
               case 1:
                  assert 0 <= arg <= 0xFF
                  raw_ai.append(arg)

               case 2:
                  assert 0 <= arg <= 0xFFFF
                  raw_ai.append(arg & 0xFF)
                  raw_ai.append((arg >> 8) & 0xFF)

               case 'skill':
                  assert arg in skill_names
                  if SKILL_SIZE == 1:
                     raw_ai.append(skill_names.index(arg))
                  elif SKILL_SIZE == 2:
                     raw_ai.append(arg & 0xFF)
                     raw_ai.append((arg >> 8) & 0xFF)

               case 'stat':
                  assert arg in STATS
                  raw_ai.append(STATS.index(arg))

   for val in raw_ai:
      f.write(f"{val},")

with open(output_file, 'w') as f:
   output_name = os.path.splitext(os.path.basename(output_file))[0]
   header_guard = output_name.upper()
   f.write(f'#ifndef {header_guard}_HPP\n')
   f.write(f'#define {header_guard}_HPP\n')
   f.write('#include <iterator>\n')
   f.write('#include <array>\n')
   f.write('#include "common_classes.hpp"\n')
   f.write('#include "generated/skills.hpp"\n')
   for enemy in enemies.values():
      name = enemy["graphic"]
      f.write(f'#include "generated/enemy_graphics/{name}_pal.hpp"\n')
      f.write(f'#include "generated/enemy_graphics/{name}.hpp"\n')
   for battle in battles.values():
      name = battle["background"]
      f.write(f'#include "generated/battle_backgrounds/{name}_pal.hpp"\n')
      f.write(f'#include "generated/battle_backgrounds/{name}.hpp"\n')
   enemies_enum_data = []
   # Write ai
   f.write(f'namespace enemy_ai {{\n')
   for i, (_, data) in enumerate(enemies.items()):
      f.write(f'inline constexpr char8_t ai_{i}[] = {{\n')
      process_ai(data['ai'], f)
      f.write(f'}};\n')
   f.write(f'}}\n')
   # Write enemies
   f.write('inline constexpr enemy enemy_information[]{\n')
   for i, (name, data) in enumerate(enemies.items()):
      enemies_enum_data.append((i, name))
      assert len(data["name"]) <= 24
      f.write(f'{{.name=u8"{data["name"]}", .stats={{\n')
      for stat in STAT_ORDER:
         f.write(f'.{stat} = {data["stats"][stat]},')
      f.write(f'\n}},.exp={{{data["stats"]["exp"]}}},.gold={{{data["stats"]["gold"]}}},.palette={{std::to_array({data["graphic"]}::palette)}}\n')
      f.write(f',.sprite={{std::to_array({data["graphic"]}::sprite)}},.ai={{enemy_ai::ai_{i}}}}},\n')
   f.write('};\n')
   f.write('enum struct enemy_indexes : std::uint16_t {\n')
   for i, name in enemies_enum_data:
      f.write(f'{name} = {i},\n')
   f.write('no_enemy = 0xFFFF,\n')
   f.write('};\n')
   # Write backgrounds
   f.write('namespace battle_backgrounds{\n')
   seen_bgs = set()
   for name, data in battles.items():
      bg = data["background"]
      if bg not in seen_bgs:
         f.write(f'inline constexpr battle_background {bg}{{.palette={{std::to_array({bg}::palette)}}, .graphic={{std::to_array({bg}::background)}}}};\n')
      seen_bgs.add(bg)
   f.write('}\n')
   battles_enum_data = []
   f.write('inline constexpr battle battles[]{\n')
   for i, (name, data) in enumerate(battles.items()):
      battles_enum_data.append((i, name))
      num_enemies = len(data)
      if not 0 < num_enemies <= 8:
         sys.exit(f"Invalid number of enemies in battle {name}")
      f.write("{.enemy_indexes={")
      for enemy_index in range(8):
         try:
            enemy = data["enemies"][enemy_index]
            if enemy not in enemies:
               sys.exit(f"Unknown enemy {enemy} in battle {name}")
            f.write(f"static_cast<std::uint16_t>(enemy_indexes::{enemy}),")
         except IndexError:
            f.write(f"static_cast<std::uint16_t>(enemy_indexes::no_enemy),")
      f.write(f"\n}},.background=&battle_backgrounds::{data['background']}}},\n")
   f.write('};\n')
   f.write('enum struct battle_indexes : std::uint16_t {\n')
   for i, name in battles_enum_data:
      f.write(f'{name} = {i},\n')
   f.write('num_battles\n')
   f.write('};\n')
   f.write("#endif\n")
