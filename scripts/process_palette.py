import cv2
import sys
import os

import common

if len(sys.argv) != 3:
   sys.exit(f'{sys.argv[0]} palette_file output_file')

palette_file = sys.argv[1]
output_file = sys.argv[2]

pal_raw = cv2.imread(palette_file)

pal = []
for row in pal_raw:
   for r, g, b in row:
      pal.append((r, g, b))

with open(output_file, 'w') as f:
   realpath = os.path.realpath(palette_file)
   base_name = str(realpath).split('/')[-2]
   header_guard = base_name.upper()
   gba_pal1 = [common.make_gba_color(r, g, b) for r, g, b in pal]
   gba_pal2 = []
   # Pack palette into 32-bit integers as well
   for a, b in common.grouped(gba_pal1, 2):
      gba_pal2.append(int(b << 16 | a))
   f.write(
      f'#ifndef {header_guard}_PALETTE_DATA_HPP\n'
      f'#define {header_guard}_PALETTE_DATA_HPP\n'
      f'#include <cstdint>\n'
      f'namespace {base_name} {{\n'
      f'inline constexpr std::uint32_t palette[]{common.to_cpp_array(gba_pal2)};\n'
      f'}}\n'
      f'#endif\n'
   )