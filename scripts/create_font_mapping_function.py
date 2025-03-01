import sys
from font_mapping import FONT_MAPPING
import common

if len(sys.argv) != 2:
   sys.exit(f'Usage: {sys.argv[0]} output_file')

with open(sys.argv[1], 'w') as f:
   f.write(f'#ifndef FONT_MAPPING_HPP\n')
   f.write(f'#define FONT_MAPPING_HPP\n')
   f.write(f'#include <array>\n')
   f.write(f'#include <utility>\n')
   signatures_and_sizes = [
      ('consteval std::array<char8_t, N - 1> to_varwidth_font(const char8_t (&text)[N])', 'N - 1'),
      ('consteval std::array<char8_t, N> to_varwidth_font(const std::array<char8_t, N>& text)', 'N'),
   ]
   for sig, size in signatures_and_sizes:
      f.write(f'template<std::size_t N>\n')
      f.write(f'{sig}\n')
      f.write(f'{{\n')
      # This is dumb but std::map isn't constexpr until C++26
      f.write(f'static constexpr auto mapping = [](char8_t c) {{\n')
      for from_, to in FONT_MAPPING.items():
         f.write(f"if (c == u8'{common.to_hex_code(ord(from_))}') {{ return u8'{common.to_hex_code(to)}'; }}\n")
      f.write(f'std::unreachable();\n')
      f.write(f'}};\n')
      f.write(f'std::array<char8_t, {size}> to_ret;\n')
      f.write(f'for (std::size_t i = 0; i < to_ret.size(); ++i) {{\n')
      f.write(f'   to_ret[i] = mapping(text[i]);\n')
      f.write(f'}}\n')
      f.write(f'return to_ret;\n')
      f.write(f'}}\n')
   f.write(f'#endif\n')
