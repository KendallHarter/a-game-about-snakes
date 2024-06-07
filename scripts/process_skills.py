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
   f.write('enum struct skill_indexes : std::uint8_t {\n')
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
      # Assume 4, 3 signed fixed point for multipliers
      # speed_mult is 5 bits; 2, 3 unsigned fixed point though
      for int_bits, frac_bits, mult_name in {(4, 3, 'atk_mult'), (4, 3, 'def_mult'), (4, 3, 'hit_mult'), (2, 3, 'speed_mult')}:
         mult = abs(skill[mult_name])
         max_int = (1 << int_bits) - 1
         max_frac = (1 << frac_bits) - 1
         int_val = int(mult)
         frac_val = (mult - int_val) * (1 << frac_bits)
         assert int_val <= max_int, f'Skill {name} has invalid {mult_name} integer value of {int_val} (should be 0 <= val <= {max_int})'
         assert frac_val <= max_frac and int(frac_val) == frac_val, f'Skill {name} has invalid {mult_name} fraction with {mult}'
      f.write(f'''{{
         .attack_multiplier = skill_mult{{{skill["atk_mult"]}}},
         .defense_multiplier = skill_mult{{{skill["def_mult"]}}},
         .hit_multiplier = skill_mult{{{skill["hit_mult"]}}},
         .mp_cost = {skill["cost"]},
         .attack_stat = stat::{skill["atk_stat"]},
         .defense_stat = stat::{skill["def_stat"]},
         .default_targetting_and_dead_targetting_and_rank
            = static_cast<std::uint8_t>(default_target::{skill["default_target"]})
            | (static_cast<std::uint8_t>(dead_targetting::{skill["dead_targetting"]}) << 1)
            | (static_cast<std::uint8_t>({skill["speed_mult"]} * 8) << 3),
         .targetting_type = target_type::{skill["target_type"]},
      }},''')
   f.write('};\n')
   f.write('#endif\n')
