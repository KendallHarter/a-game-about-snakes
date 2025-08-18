import yaml
import sys
import os

if len(sys.argv) != 3:
   sys.exit(f'Usage:\n{sys.argv[0]} assets_directory output_file')

assets_dir = sys.argv[1]
output_file = sys.argv[2]

with open(f'{assets_dir}/skills.yaml') as f:
   skills = yaml.safe_load(f)

anim_deps = []
for data in skills.values():
   if 'anim' in data:
      anim_deps.append(data['anim'])

VALID_STATS = {'cur_hp', 'cur_mp', 'max_hp', 'max_mp', 'attack', 'defense', 'm_attack', 'm_defense', 'speed', 'accuracy'}
VALID_DEFAULT_TARGETS = {'enemy', 'ally'}
VALID_TARGET_TYPE = {'single', 'party', 'self', 'all'}
VALID_DEAD_TARGETTING = {'can_target', 'cannot_target', 'can_only_target'}

with open(output_file, 'w') as f:
   output_name = os.path.splitext(os.path.basename(output_file))[0]
   header_guard = output_name.upper()
   f.write(f'#ifndef {header_guard}_HPP\n')
   f.write(f'#define {header_guard}_HPP\n')
   f.write(f'#include "common_classes.hpp"\n')
   f.write(f'#include "constants.hpp"\n')
   for anim in anim_deps:
      f.write(f'#include "generated/{anim}.hpp"\n')
   f.write('enum struct skill_indexes : std::uint8_t {\n')
   for i, name in enumerate(skills.keys()):
      f.write(f'{name} = {i},\n')
   f.write('};\n')
   f.write(f'inline constexpr auto num_skills = {len(skills)};')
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
      MULTIPLIERS = {
         (4, 3, 'atk_mult'),
         (4, 3, 'def_mult'),
         (4, 3, 'hit_mult'),
         (4, 3, 'evade_mult'),
         (2, 3, 'speed_mult'),
         (3, 5, 'min_random_mult'),
         (3, 5, 'max_random_mult'),
      }
      RANDOM_MULTS = {
         ('min_random_mult', 'default_min_random_damage_mult'),
         ('max_random_mult', 'default_max_random_damage_mult'),
      }
      for int_bits, frac_bits, mult_name in MULTIPLIERS:
         if mult_name not in skill:
            if mult_name == 'min_random_mult' or mult_name == 'max_random_mult':
               continue
            else:
               sys.exit(f'Missing multiplier {mult_name} in skill {name}')
         mult = abs(skill[mult_name])
         max_int = (1 << int_bits) - 1
         max_frac = (1 << frac_bits) - 1
         int_val = int(mult)
         frac_val = (mult - int_val) * (1 << frac_bits)
         assert int_val <= max_int, f'Skill {name} has invalid {mult_name} integer value of {int_val} (should be 0 <= val <= {max_int})'
         assert frac_val <= max_frac and int(frac_val) == frac_val, f'Skill {name} has invalid {mult_name} fraction with {mult}'
      for mult_name, mult_default in RANDOM_MULTS:
         if mult_name not in skill:
            skill[mult_name] = mult_default
         else:
            skill[mult_name] = f'damage_mult{{static_cast<double>({skill[mult_name]})}}'

      if 'name' in skill:
         skill_name = f'u8"{skill["name"]}"'
      else:
         skill_name = 'nullptr'
      if 'desc' in skill:
         assert len(skill['desc']) <= 28, f'{name} has more than 28 characters in description ({len(skill["desc"])})'
         skill_desc = f'u8"{skill["desc"]}"'
      else:
         skill_desc = 'nullptr'
      if 'anim' in skill:
         anim = f'&battle_animations::{skill["anim"]}'
      else:
         anim = 'nullptr'
      f.write(f'''{{
         .attack_multiplier = attack_defense_mult{{static_cast<double>({skill["atk_mult"]})}},
         .defense_multiplier = attack_defense_mult{{static_cast<double>({skill["def_mult"]})}},
         .hit_multiplier = hit_evade_mult{{static_cast<double>({skill["hit_mult"]})}},
         .evade_multiplier = hit_evade_mult{{static_cast<double>({skill["evade_mult"]})}},
         .min_random_multiplier = {{{skill["min_random_mult"]}}},
         .max_random_multiplier = {{{skill["max_random_mult"]}}},
         .attack_defense_stat
            = static_cast<std::uint8_t>(stat::{skill["atk_stat"]})
            | static_cast<std::uint8_t>(stat::{skill["def_stat"]}) << 4,
         .default_targetting_and_dead_targetting_and_speed_mult
            = static_cast<std::uint8_t>(default_target::{skill["default_target"]})
            | (static_cast<std::uint8_t>(dead_targetting::{skill["dead_targetting"]}) << 1)
            | (static_cast<std::uint8_t>({skill["speed_mult"]} * 8) << 3),
         .targetting_type = target_type::{skill["target_type"]},
         .mp_cost = {skill["mp_cost"]},
         .exp_cost = {skill["exp_cost"]},
         .name = {skill_name},
         .description = {skill_desc},
         .anim = {anim},
      }},''')
   f.write('};\n')
   f.write('#endif\n')
