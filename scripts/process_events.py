import yaml
import sys
import json
import common
import math
from common import to_hex_code, escape_chars, format_var_width_text
from font_mapping import FONT_MAPPING

TEXT_WIDTH = 28
TEXT_HEIGHT = 3

if len(sys.argv) < 7:
   sys.exit(f"Usage:\n{sys.argv[0]} assets_folder input_file header_output_file id_output_file json_font_width_file map_names...")

assets_folder = sys.argv[1]
input_file = sys.argv[2]
header_output_file = sys.argv[3]
id_output_file = sys.argv[4]
width_file = sys.argv[5]
map_names_list = sys.argv[6:]

with open(width_file) as f:
   text_widths = json.load(f)

# I'd like to reuse this enum from the battles script (which is commented out)
# But doing so is kinda really hard right now so just do this
battle_names = {}
with open(f"{assets_folder}/battles.yaml") as f:
   battles = yaml.safe_load(f)
   # Assume the order will be consistent between different files
   # This is kinda bad but oh well
   for i, (battle_name, _) in enumerate(battles.items()):
      battle_names[battle_name] = i
   battle_names['dummy'] = 0xFFFF

map_names = {}
for i, map_name in enumerate(map_names_list):
   map_names[map_name] = i

with open(input_file) as f:
   events = yaml.safe_load(f)

DIRECTION = {
   "down": 0,
   "up": 1,
   "left": 2,
   "right": 3
}

# Is there a better way to represent this?
ITEM = {
   'potion': 0,
   'big_potion': 1,
   'reviver': 2,
   'rejuvenator': 3,
}

def extract_command_and_args(event):
   assert event[0] == '{'
   end_command = event.index('}')
   command = event[1:end_command]
   # only extract args if needed
   args = []
   if end_command + 1 < len(event) and event[end_command + 1] == '(':
      end_args = event.index(')')
      args = event[end_command + 2:end_args].split(',')
   return command, args

event_flags = {}
# Build the event flags dict
def build_flag_list(event_list):
   for event in event_list:
      for event_info in event:
         if type(event_info) == list:
            build_flag_list([event_info])
         elif event_info[0] == '{':
            command, args = extract_command_and_args(event_info)
            if command == "set_flag":
               event_flags[args[0]] = len(event_flags)

deactivate_flags = []

build_flag_list(events.values())

# First element is the id of the command
# Other elements are the size of the inputs in bytes, negative if it is signed
# Or if it's a string it's the name of a dict and produces an enum
#     (a string instead of the dict so the name can be output)
EVENT_COMMANDS = {
   "null": (0,),
   "display_text": (1, 1, 1, 1),
   "erase_self": (2,),
   "move_player": (3, -1, -1, 1),
   "move_self": (4, -1, -1, 1),
   "teleport_self": (5, -1, -1),
   "change_direction": (6, "DIRECTION"),
   "set_flag": (7, "event_flags"),
   "unset_flag": (8, "event_flags"),
   "if_else_flag_set": (9, "event_flags", 2),
   "end_event": (10,),
   "jump": (11, 2),
   "clear_textbox": (13,),
   "yes_no": (14, 2),
   "wait_for_a": (15,),
   "battle": (16, "battle_names"),
   "change_map": (17, "map_names", 2, 2, 1),
   "give_item": (18, "ITEM"),
   "win_game": (19,),
   "teleport_player": (20, -2, -2),
}

PSEUDO_OPS = {
   "if_else_flag_not_set": "if_else_flag_set",
   "if_flag_set": "if_else_flag_set",
   "if_flag_not_set": "if_else_flag_set",
}

event_name_to_id = {}
# First event is the null event; put an empty string in there to represent it
events_data = ['']

def split_into_text_boxes(string: str) -> list[str]:
   words = string.split(' ')
   to_ret = []
   cur_x = 0
   cur_y = 0
   cur_text = ''
   # TODO: Process newlines in the text
   for word in words:
      assert '\n' not in word, "Newlines are not supported"
      assert len(word) <= TEXT_WIDTH, f"{word} too long"
      if cur_x + len(word) + 1 > TEXT_WIDTH:
         cur_x = 0
         cur_y += 1
         if cur_y == TEXT_HEIGHT:
            to_ret.append(cur_text[:])
            cur_y = 0
            cur_text = ''
         else:
            cur_text += '\n'
      else:
         if cur_text != '':
            cur_text += ' '
            cur_x += 1
      cur_text += word
      cur_x += len(word)
   if cur_text != '':
      to_ret.append(cur_text[:])
   return to_ret

def process_event(event_name: str, event) -> str:
   def output_arg(arg, arg_info):
      event_output = ""
      if type(arg_info) == int:
         arg_val = int(arg)
         if arg_info < 0:
            max_value = (1 << (abs(8 * arg_info) - 1)) - 1
            min_value = -(1 << (abs(8 * arg_info) - 1))
         else:
            max_value = (1 << (8 * arg_info)) - 1
            min_value = 0
         assert min_value <= arg_val <= max_value, f"Out of range parameter in event {event_name}"
         # Adjust negative values to be positive for output
         if arg_val < 0:
            arg_val = (1 << abs(8 * arg_info)) - ~arg_val - 1
         for i in range(abs(arg_info)):
            output_val = (arg_val >> (i * 8)) & 0xFF
            event_output += to_hex_code(output_val)
      elif type(arg_info) == str:
         mapping = globals()[arg_info]
         assert arg in mapping, f"Invalid parameter {arg} in command {command} in event {event_name}"
         arg_val = mapping[arg]
         max_value = max(mapping.values())
         if max_value == 0 or max_value == 1:
            num_bytes = 1
         else:
            num_bytes = math.ceil(math.log2(max_value) / 8)
         for i in range(num_bytes):
            output_val = (arg_val >> (i * 8)) & 0xFF
            event_output += to_hex_code(output_val)
      return event_output

   # Make a copy of the event data because it can be manipulated later, which
   # we don't want to propogate
   event = event[:]
   true_branches = {}
   event_output = ""
   for event_no, event_data in enumerate(event):
      # If it's an empty string just skip it
      if len(event_data) == 0:
         continue
      # If the data ends with a newline it's cuz of some weird processing stuff,
      # so remove it
      if event_data[-1] == '\n':
         event_data = event_data[:-1]
      # Doesn't start with { and is a string, this is a textbox
      if type(event_data) == str and event_data[0] != '{':
         text_pages = format_var_width_text(event_data, text_widths, TEXT_WIDTH * 8, TEXT_HEIGHT)
         for page in text_pages:
            while len(page) != 3:
               page.append([])
            event_output += to_hex_code(EVENT_COMMANDS["display_text"][0])
            for line in page:
               event_output += to_hex_code(len(line))
            for line in page:
               for c in line:
                  event_output += common.to_hex_code(FONT_MAPPING[c])
            event_output += to_hex_code(EVENT_COMMANDS["wait_for_a"][0])
      elif type(event_data) == list:
         event_output += process_event(event_name, event_data)
      else:
         command, args = extract_command_and_args(event_data)
         base_command = command
         if command not in EVENT_COMMANDS and command not in PSEUDO_OPS:
            sys.exit(f"Illegal command {command} in event {event_name}")
         psuedo_op = ""
         if command in PSEUDO_OPS:
            psuedo_op = command
            command = PSEUDO_OPS[command]
         # Stupid hackish workaround
         if command != "yes_no":
            event_output += to_hex_code(EVENT_COMMANDS[command][0])
         num_args = len(EVENT_COMMANDS[command]) - 1
         if num_args > 0:
            # Special case for if statements
            if command == "if_else_flag_set":
               match psuedo_op:
                  # Swap order of true/false branches
                  case "if_else_flag_not_set":
                     event[event_no + 1], event[event_no + 2] = event[event_no + 2], event[event_no + 1]
                  # Add a null branch
                  case "if_flag_set":
                     event.insert(event_no + 2, [""])
                  case "if_flag_not_set":
                     event.insert(event_no + 1, [""])
               assert len(args) != len(EVENT_COMMANDS[command]) - 1, f"Wrong number of arguments for {base_command}"
               event_output += output_arg(args[0], EVENT_COMMANDS[command][1])
               # Truth branch
               len_true_branch = len(process_event(event_name, event[event_no + 1])) // 4
               # Add three because of the added jump command
               len_true_branch += 3
               event_output += output_arg(len_true_branch, EVENT_COMMANDS[command][2])
               # False branch
               len_false_branch = len(process_event(event_name, event[event_no + 2])) // 4
               # Mark the true branch with the jump length needed
               true_branches[event_no + 1] = len_false_branch
            elif command == "yes_no":
               # This is super hackish but I guess it works
               text_pages = format_var_width_text(event[event_no + 1][0], text_widths, TEXT_WIDTH * 8, TEXT_HEIGHT)
               assert len(text_pages) == 1, "Yes/no prompt is too long to fit in a single textbox"
               for page in text_pages:
                  while len(page) != 3:
                     page.append([])
                  event_output += to_hex_code(EVENT_COMMANDS["display_text"][0])
                  for line in page:
                     event_output += to_hex_code(len(line))
                  for line in page:
                     for c in line:
                        event_output += common.to_hex_code(FONT_MAPPING[c])
               # Make sure the text isn't processed twice
               event[event_no + 1] = ''
               event_output += to_hex_code(EVENT_COMMANDS[command][0])
               len_true_branch = len(process_event(event_name, event[event_no + 2])) // 4
               len_true_branch += 3
               event_output += output_arg(len_true_branch, EVENT_COMMANDS[command][1])
               len_false_branch = len(process_event(event_name, event[event_no + 3])) // 4
               true_branches[event_no + 2] = len_false_branch
            else:
               assert len(args) == num_args, f"Wrong number of parameters in event {event_name} for command {base_command}"
               for arg, arg_info in zip(args, EVENT_COMMANDS[command][1:]):
                  event_output += output_arg(arg, arg_info)
      # At the end of the event; if it's a true branch insert a jump
      if event_no in true_branches:
         event_output += to_hex_code(EVENT_COMMANDS["jump"][0])
         event_output += output_arg(true_branches[event_no], EVENT_COMMANDS["jump"][1])
   return event_output

for id, (event_name, event) in enumerate(events.items()):
   event_name_to_id[event_name] = 1 + id
   events_data.append(process_event(event_name, event))
   try:
      flag = event_name.split('#')[1]
      if flag not in event_flags:
         sys.exit(f"Illegal deactivation flag {flag} in event {event_name}")
      deactivate_flags.append(event_flags[flag])
   except IndexError:
      deactivate_flags.append(0xFFFF)


with open(header_output_file, 'w') as f:
   f.write(f"#ifndef GLOBAL_EVENTS_HPP\n")
   f.write(f"#define GLOBAL_EVENTS_HPP\n")
   f.write(f"#include <cstdint>\n")
   f.write(f"#include <span>\n")
   f.write(f"#include <tuple>\n")
   f.write(f'#include "common_classes.hpp"\n')
   f.write(f'#include "bitset.hpp"\n')
   f.write(f'#include "generated/battles.hpp"\n')
   f.write(f"namespace events {{\n")
   f.write(f"using flags_t = bitset<{len(event_flags)}>;\n")
   f.write(f"template<std::uint8_t> struct get_args_struct;\n")
   enums_created = set()
   for command, i in EVENT_COMMANDS.items():
      f.write(f"inline constexpr std::uint8_t {command} = {i[0]};\n")
      # Write enums if needed
      for arg_no, arg in enumerate(i[1:]):
         if type(arg) == str and arg not in enums_created:
            mapping = globals()[arg]
            # Declare underlying type so as to make it smaller
            max_value = max(mapping.values())
            if max_value == 0 or max_value == 1:
               num_bytes = 1
            else:
               num_bytes = math.ceil(math.log2(max_value) / 8)
            assert num_bytes == 1 or num_bytes == 2
            if type(next(iter(mapping.values()))) != str:
               enum_name = arg.lower()
               f.write(f"enum class {enum_name} : uint_width<{num_bytes}> {{\n")
               for name, value in mapping.items():
                  f.write(f"{name} = {value},\n")
               f.write(f"}};\n")
               enums_created.add(arg)
      f.write(f"template<> struct get_args_struct<{i[0]}> {{\n")
      f.write(f"auto operator()(auto& i, [[maybe_unused]] std::span<const char8_t> event) const noexcept {{\n")
      offset = 1
      for arg_no, arg in enumerate(i[1:]):
         if type(arg) == int:
            template = "int_width"
            if arg > 0:
               template = "uint_width"
            assert arg == 0 or abs(arg) == 1 or abs(arg) == 2
            if abs(arg) == 1:
               f.write(f"const {template}<{abs(arg)}> arg{arg_no} = event[i + {offset}];\n")
               offset += 1
            else:
               f.write(f"const {template}<{abs(arg)}> arg{arg_no} = static_cast<unsigned>(event[i + {offset}]) | (static_cast<unsigned>(event[i + {offset} + 1]) << 8);\n")
               offset += 2
         elif type(arg) == str:
            mapping = globals()[arg]
            max_value = max(mapping.values())
            # If it's a dict of string we just return a std::uint16_t (hacky as heck)
            if type(max_value) != str:
               if max_value == 0 or max_value == 1:
                  num_bytes = 1
               else:
                  num_bytes = math.ceil(math.log2(max_value) / 8)
               assert num_bytes == 1 or num_bytes == 2
               enum_name = arg.lower()
               if num_bytes == 1:
                  f.write(f"const auto arg{arg_no} = static_cast<{enum_name}>(event[i + {offset}]);\n")
                  offset += 1
               else:
                  f.write(f"const auto arg{arg_no} = static_cast<{enum_name}>(event[i + {offset}] | (event[i + {offset} + 1] << 8));\n")
                  offset += 2
            else:
               f.write(f"const std::uint16_t arg{arg_no} = event[i + {offset}] | (event[i + {offset} + 1] << 8);\n")
               offset += 2
      f.write(f"i += {offset - 1};\n")
      f.write(f"return std::make_tuple(\n")
      comma = ''
      for arg_no, arg in enumerate(i[1:]):
         f.write(f"{comma}arg{arg_no}\n")
         comma = ','
      f.write(f");\n")
      f.write(f"}}\n")
      f.write(f"}};\n")
   f.write(f"template<std::uint8_t I> inline constexpr auto get_args = get_args_struct<I>{{}};\n")
   for i, event in enumerate(events_data):
      if len(event) > 0:
         grouped = common.grouped(event, 4)
         hex_seqs = ["u8'" + "".join(x) + "'" for x in grouped]
         f.write(f"inline constexpr char8_t event{i}_data[]{{{','.join(hex_seqs)}}};\n")
   f.write(f"inline constexpr event_data data[]{{\n")
   for i, event in enumerate(events_data):
      if len(event) == 0:
         f.write(f'{{0xFFFF, {{}}}},\n')
      else:
         f.write(f"{{{deactivate_flags[i - 1]}, event{i}_data}},\n")
   f.write(f"}};\n")
   # Do some sanity checking
   for battle_name in battle_names.keys():
      if battle_name != 'dummy':
         f.write(f"static_assert(static_cast<std::uint16_t>(battle_names::{battle_name}) == static_cast<std::uint16_t>(battle_indexes::{battle_name}));\n")
   f.write(f"}}\n")
   f.write(f"#endif\n")

with open(id_output_file, 'w') as f:
   json.dump(event_name_to_id, f)
