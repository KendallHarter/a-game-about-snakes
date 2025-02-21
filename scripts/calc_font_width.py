import sys
import cv2
import json
import common
from font_mapping import FONT_MAPPING

if len(sys.argv) != 5:
   sys.exit(f'Usage: {sys.argv[0]} font_file palette_file hpp_output_file json_output_file')

DEFAULT_WIDTH = 4

font_file = sys.argv[1]
palette_file = sys.argv[2]
hpp_output_file = sys.argv[3]
json_output_file = sys.argv[4]

font = cv2.imread(font_file)
palette = cv2.imread(palette_file)

assert len(palette) == 1
assert len(palette[0]) == 16

background_color = palette[0][0]

px_height = len(font)
px_width = len(font[0])

assert px_width % 8 == 0
assert px_height % 8 == 0

tile_width = px_width // 8
tile_height = px_height // 8

widths = []
for tile_y in range(tile_height):
   for tile_x in range(tile_width):
      farthest = -1
      for y in range(8):
         for x in range(8):
            if (font[tile_y * 8  + y][tile_x * 8 + x] != background_color).any():
               farthest = max(farthest, x)
      if farthest == -1:
         farthest = DEFAULT_WIDTH - 1
      widths.append(2 + farthest)

with open(hpp_output_file, 'w') as f:
   f.write(f'#ifndef FONT_WIDTH_HPP\n')
   f.write(f'#define FONT_WIDTH_HPP\n')
   f.write(f'#include <cstdint>\n')
   f.write(f'inline constexpr std::uint8_t font_widths[] = {common.to_cpp_array(widths)};\n')
   f.write(f'#endif\n')

with open(json_output_file, 'w') as f:
   f.write(json.dumps(widths))
