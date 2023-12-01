import json
import sys
import os
import common

FLIPPED_HORZ_FLAG = 0x80000000
FLIPPED_VERT_FLAG = 0x40000000
FLIPPED_DIAG_FLAG = 0x20000000
FLIPPED_HEX_FLAG  = 0x10000000

if len(sys.argv) != 4:
   sys.exit(f"Usage:\n{sys.argv[0]} tile_offset input_file output_file")

tile_offset = int(sys.argv[1])
input_file = sys.argv[2]
output_file = sys.argv[3]

with open(input_file) as f:
   map_info = json.load(f)

width = map_info["width"]
height = map_info["height"]
layers = map_info["layers"]

low_output_tiles = []
high_output_tiles = []

assert len(layers) == 2
for output_tiles, layer in zip((low_output_tiles, high_output_tiles), layers):
   # Only tile layers are supported for now
   # Eventually object layers will want to be supported
   assert layer["type"] == "tilelayer"

   for tile in layer["data"]:
      # Don't support this because the GBA doesn't support it
      assert not tile & FLIPPED_DIAG_FLAG
      tile_no = tile & ~(FLIPPED_HORZ_FLAG | FLIPPED_VERT_FLAG | FLIPPED_DIAG_FLAG | FLIPPED_HEX_FLAG)
      tile_no -= 1
      tile_no += tile_offset
      flipped_horz = bool(tile & FLIPPED_HORZ_FLAG)
      flipped_vert = bool(tile & FLIPPED_VERT_FLAG)
      # TODO: Palette numbers?
      palette_no = 0
      output_tiles.append(
         tile_no |
         (flipped_horz << 10) |
         (flipped_vert << 11) |
         (palette_no << 12)
      )

output_name = os.path.splitext(os.path.basename(input_file))[0]
header_guard = output_name.upper()
with open(output_file, 'w') as f:
   f.write(f"#ifndef MAP_{header_guard}_HPP\n")
   f.write(f"#define MAP_{header_guard}_HPP\n")
   f.write(f'#include "common_classes.hpp"\n')
   f.write(f"namespace {output_name} {{\n")
   f.write(f"inline constexpr std::uint16_t raw_tiles_low[]{common.to_cpp_array(low_output_tiles)}\n")
   f.write(f"inline constexpr std::uint16_t raw_tiles_high[]{common.to_cpp_array(high_output_tiles)}\n")
   f.write(f"inline constexpr map_data map{{{width}, {height}, raw_tiles_low, raw_tiles_high}};\n")
   f.write(f"}}\n")
   f.write(f"#endif\n")
