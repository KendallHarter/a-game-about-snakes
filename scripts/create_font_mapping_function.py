import sys
from font_mapping import FONT_MAPPING
import common

if len(sys.argv) != 2:
   sys.exit(f'Usage: {sys.argv[0]} output_file')

with open(sys.argv[1], 'w') as f:
   f.write(f'#ifndef FONT_MAPPING_HPP\n')
   f.write(f'#define FONT_MAPPING_HPP\n')
   f.write(f'#include <array>\n')
   f.write(f'#include <unordered_map>\n')
   f.write(f'template<std::size_t N>\n')
   f.write(f'consteval std::array<char8_t, N - 1> to_varwidth_font(const char8_t (&text)[N])')
   f.write(f'{{\n')
   f.write(f'const std::unordered_map<char8_t, char8_t> mapping{{\n')
   for from_, to in FONT_MAPPING.items():
      f.write(f"{{u8'{common.to_hex_code(ord(from_))}', u8'{common.to_hex_code(to)}'}},\n")
   f.write(f'}};\n')
   f.write(f'std::array<char8_t, N - 1> to_ret;\n')
   f.write(f'for (std::size_t i = 0; i < N - 1; ++i) {{\n')
   f.write(f'   to_ret[i] = mapping.at(text[i]);\n')
   f.write(f'}}\n')
   f.write(f'return to_ret;\n')
   f.write(f'}}\n')
   f.write(f'#endif\n')
