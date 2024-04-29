import cv2
import sys
import os

import common

if len(sys.argv) != 4:
   sys.exit(f'{sys.argv[0]} palette_file input_file output_file')

palette_file = sys.argv[1]
input_file = sys.argv[2]
output_file = sys.argv[3]

input_name = os.path.splitext(os.path.basename(input_file))[0]

pal_raw = cv2.imread(palette_file)
assert len(pal_raw) == 1
assert len(pal_raw[0]) == 16

pal = []
for row in pal_raw:
   for r, g, b in row:
      pal.append((r, g, b))

image_data = cv2.imread(input_file)
assert len(image_data) % 8 == 0
assert len(image_data[0]) % 8 == 0

raw_vals = []
for base_y in range(len(image_data) // 8):
   for base_x in range(len(image_data[0]) // 8):
      for y in range(8):
         add_value = False
         prev_value = 0
         for x in range(8):
            r, g, b = image_data[base_y * 8 + y][base_x * 8 + x]
            try:
               index = pal.index((r, g, b))
               if add_value:
                  raw_vals.append((index << 4) | prev_value)
                  add_value = False
               else:
                  add_value = True
                  prev_value = index
            except ValueError:
               sys.exit(f'Color {(r, g, b)} at {(base_x * 8 + x, base_y * 8 + y)} in "input_file" not found in palette')

image = []

# Compact into 32-bit integers for faster DMA transfers
for a, b, c, d in common.grouped(raw_vals, 4):
   image.append(int(d << 24 | c << 16 | b << 8 | a))

with open(output_file, 'w') as f:
   # We want the second-to-last part of the path
   realpath = os.path.realpath(palette_file)
   base_name = str(realpath).split('/')[-2]
   header_guard = input_name.upper()
   f.write(
      f'#ifndef {base_name.upper()}_{header_guard}_IMAGE_DATA\n'
      f'#define {base_name.upper()}_{header_guard}_IMAGE_DATA\n'
      f'#include <cstdint>\n'
      f'namespace {base_name} {{\n'
      f'inline constexpr std::uint32_t {input_name}[]{common.to_cpp_array(image)};\n'
      f'}}\n'
      f'#endif\n'
   )
