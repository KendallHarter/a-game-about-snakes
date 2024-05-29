import yaml
import sys
import os

if len(sys.argv) != 3:
   sys.exit(f'Usage:\n{sys.argv[0]} assets_directory output_file')

assets_dir = sys.argv[1]
output_file = sys.argv[2]

with open(f'{assets_dir}/skills.yaml') as f:
   skills = yaml.safe_load(f)

VALID_STATS = {'attack', 'defense', 'm_attack', 'm_defense', 'speed', 'hit'}
VALID_DEFAULT_TARGETS = {'enemy', 'ally'}
VALID_TARGET_TYPE = {'single', 'party', 'all'}
VALID_DEAD_TARGETTING = {'can_target', 'cannot_target', 'can_only_target'}

with open(output_file, 'w') as f:
   output_name = os.path.splitext(os.path.basename(output_file))[0]
   header_guard = output_name.upper()
   f.write(f'#ifndef {header_guard}_HPP\n')
   f.write(f'#define {header_guard}_HPP\n')
   f.write(f'#include "common_classes.hpp"\n')
   f.write('enum struct skill_indexes{\n')
   for i, name in enumerate(skills.keys()):
      f.write(f'{name} = {i},\n')
   f.write('};\n')
   f.write('inline constexpr skill skills[]{')
   for name, skill in skills.items():
      if skill['atk_stat'] not in VALID_STATS:
         sys.exit(f'Unknown atk_stat {skill["atk_stat"]} in skill {name}')
      if skill['def_stat'] not in VALID_STATS:
         sys.exit(f'Unknown def_stat {skill["def_stat"]} in skill {name}')
      if skill['default_target'] not in VALID_DEFAULT_TARGETS:
         sys.exit(f'Unknown default_target {skill["default_target"]} in skill {name}')
      if skill['target_type'] not in VALID_TARGET_TYPE:
         sys.exit(f'Unknown target_type {skill["target_type"]} in skill {name}')
      f.write(f'''{{
         .attack_multiplier = skill_mult{{{skill["atk_mult"]}}},
         .defense_multiplier = skill_mult{{{skill["def_mult"]}}},
         .hit_multiplier = skill_mult{{{skill["hit_mult"]}}},
         .mp_cost = {skill["cost"]},
         .attack_stat = stat::{skill["atk_stat"]},
         .defense_stat = stat::{skill["def_stat"]},
         .default_targetting_and_dead_targetting
            = static_cast<std::uint8_t>(default_target::{skill["default_target"]})
            | (static_cast<std::uint8_t>(dead_targetting::{skill["dead_targetting"]}) << 1),
         .targetting_type = target_type::{skill["target_type"]},
      }},''')
   f.write('};\n')
   f.write('#endif\n')
