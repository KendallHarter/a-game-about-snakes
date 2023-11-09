import cv2
import sys
import os
import json

import common

if len(sys.argv) < 3:
   sys.exit(f'{sys.argv[0]} output_file input_dir input_names...\ninput_names should have no extensions')

output_file = sys.argv[1]
input_dir = sys.argv[2]
input_files = sys.argv[3:]

pal_raw = cv2.imread(f'{input_dir}/palette.png')
assert len(pal_raw) == 1
assert len(pal_raw[0]) == 16

pal = []
for row in pal_raw:
   for r, g, b in row:
      pal.append((r, g, b))

images = {}

for image in input_files:
   image_data = cv2.imread(f'{input_dir}/{image}.png')
   images[image] = []
   raw_vals = []
   assert len(image_data) % 8 == 0
   assert len(image_data[0]) % 8 == 0
   # We have to process the pixels in 8x8 chunks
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
                  sys.exit(f'Color {(r, g, b)} at {(base_x * 8 + x, base_y * 8 + y)} in {image}.png not found in palette')

   # Compact into 32-bit integers for faster DMA transfers
   for a, b, c, d in zip(*([iter(raw_vals)] * 4)):
      images[image].append(int(d << 24 | c << 16 | b << 8 | a))

with open(output_file, 'w') as f:
   base_name = os.path.basename(input_dir)
   header_guard = base_name.upper()
   gba_pal1 = [common.make_gba_color(r, g, b) for r, g, b in pal]
   gba_pal2 = []
   # Pack palette into 32-bit integers as well
   for a, b in zip(*([iter(gba_pal1)] * 2)):
      gba_pal2.append(int(b << 16 | a))
   f.write(
      f'#ifndef {header_guard}_PALETTE_DATA\n'
      f'#define {header_guard}_PALETTE_DATA\n'
      f'#include <cstdint>\n'
      f'namespace {base_name} {{\n'
      f'inline constexpr std::uint32_t palette[]{common.to_cpp_array(gba_pal2)}\n'
   )
   for name, data in images.items():
      with open(f'{input_dir}/{name}.json') as f2:
         image_info = json.load(f2)
      # Assume all frames are the same size (this should always be true)
      image_size = image_info['frames'][0]['sourceSize']
      f.write(f'\ninline constexpr std::uint16_t {name}_width = {image_size["w"]};\n')
      f.write(f'inline constexpr std::uint16_t {name}_height = {image_size["h"]};\n')
      f.write(f'inline constexpr std::uint16_t {name}_frame_size = {name}_width * {name}_height / 2 / 4;\n')
      f.write(f'inline constexpr std::uint16_t {name}_num_frames = {len(image_info["frames"])};\n')
      f.write(f'inline constexpr std::uint32_t {name}[]{common.to_cpp_array(data)}\n')
   f.write(
      f'}}\n'
      f'#endif\n'
   )
