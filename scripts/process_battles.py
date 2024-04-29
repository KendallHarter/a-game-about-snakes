import yaml
import sys
import os

if len(sys.argv) != 3:
   sys.exit(f'Usage:\n{sys.argv[0]} assets_directory output_file')

assets_dir = sys.argv[1]
output_file = sys.argv[2]

with open(f'{assets_dir}/enemies.yaml') as f:
   enemies = yaml.safe_load(f)

with open(f'{assets_dir}/battles.yaml') as f:
   battles = yaml.safe_load(f)

STAT_ORDER = ('max_hp', 'max_mp', 'attack', 'defense', 'm_attack', 'm_defense', 'speed', 'hit')

with open(output_file, 'w') as f:
   output_name = os.path.splitext(os.path.basename(output_file))[0]
   header_guard = output_name.upper()
   f.write(f'#ifndef {header_guard}_HPP\n')
   f.write(f'#define {header_guard}_HPP\n')
   f.write('#include <iterator>\n')
   f.write('#include "common_classes.hpp"\n')
   for name in enemies.keys():
      f.write(f'#include "generated/enemy_graphics/{name}_pal.hpp"\n')
      f.write(f'#include "generated/enemy_graphics/{name}.hpp"\n')
   enemies_enum_data = []
   f.write('constexpr enemy enemy_information[]{\n')
   for i, (name, data) in enumerate(enemies.items()):
      enemies_enum_data.append((i, name))
      f.write('{.stats={\n')
      for stat in STAT_ORDER:
         f.write(f'.{stat} = {data["stats"][stat]},')
      f.write(f'\n}},.palette={{std::to_array({name}::palette)}}\n')
      f.write(f',.sprite={{std::to_array({name}::sprite)}}}}\n')
   f.write('};\n')
   f.write('enum struct enemy_indexes : std::uint16_t {\n')
   for i, name in enemies_enum_data:
      f.write(f'{name} = {i},\n')
   f.write('no_enemy = 0xFFFF,\n')
   f.write('};\n')
   battles_enum_data = []
   f.write('constexpr battle battles[]{\n')
   for i, (name, data) in enumerate(battles.items()):
      battles_enum_data.append((i, name))
      num_enemies = len(data)
      if not 0 < num_enemies <= 8:
         sys.exit(f"Invalid number of enemies in battle {name}")
      f.write("{{")
      for enemy_index in range(8):
         try:
            enemy = data[enemy_index]
            if enemy not in enemies:
               sys.exit(f"Unknown enemy {enemy} in battle {name}")
            f.write(f"static_cast<std::uint16_t>(enemy_indexes::{enemy}),")
         except IndexError:
            f.write(f"static_cast<std::uint16_t>(enemy_indexes::no_enemy),")
      f.write("\n}},\n")
   f.write('};\n')
   f.write('enum struct battle_indexes : std::uint16_t {\n')
   for i, name in battles_enum_data:
      f.write(f'{name} = {i},\n')
   f.write('};\n')
   f.write("#endif\n")
