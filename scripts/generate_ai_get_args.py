import sys
import yaml
from common import AI_COMMAND_LIST

if len(sys.argv) != 3:
   sys.exit(f'Usage:\n{sys.argv[0]} assets_dir output_file')

assets_dir = sys.argv[1]
output_file = sys.argv[2]

with open(f'{assets_dir}/skills.yaml') as f:
   skills = yaml.safe_load(f)

with open(output_file, 'w') as f:
   f.write(f'#ifndef ENEMY_AI_GET_ARGS_HPP\n')
   f.write(f'#define ENEMY_AI_GET_ARGS_HPP\n')
   f.write(f"#include <cstdint>\n")
   f.write(f"#include <span>\n")
   f.write(f"#include <tuple>\n")
   f.write(f'#include "common_classes.hpp"\n')
   f.write(f'#include "generated/skills.hpp"\n')
   f.write(f"template<std::uint8_t> struct get_ai_args_struct;\n")
   f.write(f"template<std::uint8_t I> inline constexpr auto get_ai_args = get_ai_args_struct<I>{{}};\n")
   f.write(f'namespace ai_commands {{\n')
   for i, (command, *_) in enumerate(AI_COMMAND_LIST):
      f.write(f'inline constexpr std::uint8_t {command} = {i};\n')
   f.write(f'}}\n')
   for i, (info, *args) in enumerate(AI_COMMAND_LIST):
      f.write(f"template<> struct get_ai_args_struct<{i}> {{\n")
      f.write(f"auto operator()(auto& i, [[maybe_unused]] std::span<const char8_t> ai) const noexcept {{\n")
      offset = 1
      for arg_no, arg in enumerate(args):
         if arg == 'skill':
            f.write(f'const auto arg{arg_no} = static_cast<skill_indexes>(ai[i + {offset}]);\n')
            offset += 1
         elif arg == 'stat':
            f.write(f'const auto arg{arg_no} = static_cast<stat>(ai[i + {offset}]);\n')
            offset += 1
         else:
            if arg == 1:
               f.write(f"const uint_width<{arg}> arg{arg_no} = ai[i + {offset}];\n")
               offset += 1
            else:
               f.write(f"const uint_width<{arg}> arg{arg_no} = ai[i + {offset}] | (ai[i + {offset} + 1] << 8);\n")
               offset += 2
      f.write(f'i += {offset - 1};')
      f.write(f"return std::make_tuple(\n")
      comma = ''
      for arg_no, arg in enumerate(args):
         f.write(f"{comma}arg{arg_no}\n")
         comma = ','
      f.write(f');\n')
      f.write(f'}}\n')
      f.write(f'}};\n')
   f.write(f'#endif\n')
