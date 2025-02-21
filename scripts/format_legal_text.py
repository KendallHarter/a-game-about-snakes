import sys
import json
import common
from font_mapping import FONT_MAPPING

TEXT_WIDTH_PX = 240
TEXT_HEIGHT_TILE = 160 // 8 - 2

if len(sys.argv) < 4:
   sys.exit(f'Usage: {sys.argv[0]} json_font_width_file hpp_output_file legal_files...')

width_file = sys.argv[1]
output_file = sys.argv[2]
input_files = sys.argv[3:]

with open(width_file) as f:
   text_widths = json.load(f)

pages = []
for input_file in input_files:
   with open(input_file) as f:
      text = f.read()
   pages.append([])
   cur_page = pages[-1]
   x = 0
   y = 0
   cur_page.append([])
   cur_line = cur_page[-1]
   for word in text.split(' '):
      if cur_line != []:
         cur_line.append(' ')
         x += text_widths[FONT_MAPPING[' ']]
      first_line = True
      for line in word.splitlines():
         word_width = 0
         if not first_line:
            x = 0
            y += 1
            if y == TEXT_HEIGHT_TILE:
               y = 0
               pages.append([])
               cur_page = pages[-1]
               cur_page.append([])
               cur_line = cur_page[-1]
            else:
               cur_page.append([])
               cur_line = cur_page[-1]
         first_line = False
         for c in line:
            if c not in FONT_MAPPING:
               sys.exit(f'Illegal character "{c}" in file "{input_file}"')
            word_width += text_widths[FONT_MAPPING[c]]
         if word_width > TEXT_WIDTH_PX:
            sys.exit(f'Word "{line}" is too long ({word_width} / {TEXT_WIDTH_PX})')
         if x + word_width > TEXT_WIDTH_PX:
            x = 0
            y += 1
            if y == TEXT_HEIGHT_TILE:
               y = 0
               pages.append([])
               cur_page = pages[-1]
               cur_page.append([])
               cur_line = cur_page[-1]
            else:
               cur_page.append([])
               cur_line = cur_page[-1]
         cur_line += line
         x += word_width

if cur_page == []:
   del pages[-1]

with open(output_file, 'w') as f:
   f.write(f'#ifndef LEGAL_FONT_HPP\n')
   f.write(f'#define LEGAL_FONT_HPP\n')
   f.write(f'#include <span>\n')
   f.write(f'#include <string_view>\n')
   for i, page in enumerate(pages):
      f.write(f'inline constexpr const std::span<const char8_t> legal_texts_page_{i}[] = {{\n')
      for line in page:
         f.write(f'std::u8string_view{{u8"')
         for c in line:
            f.write(f'{common.to_hex_code(FONT_MAPPING[c])}')
         f.write(f'", {len(line)}}},\n')
      f.write(f'}};\n')
   f.write(f'inline constexpr std::span<const std::span<const char8_t>> legal_texts[]{{\n')
   for i, _ in enumerate(pages):
      f.write(f'{{legal_texts_page_{i}}},\n')
   f.write(f'}};\n')
   f.write(f'#endif\n')
