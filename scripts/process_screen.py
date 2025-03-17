import json
import sys
import os
import common

FLIPPED_HORZ_FLAG = 0x80000000
FLIPPED_VERT_FLAG = 0x40000000
FLIPPED_DIAG_FLAG = 0x20000000
FLIPPED_HEX_FLAG  = 0x10000000

if len(sys.argv) != 3:
   sys.exit(f"Usage:\n{sys.argv[0]} input_file output_file")

input_file = sys.argv[1]
output_file = sys.argv[2]

with open(input_file) as f:
   data = json.load(f)

layers = data["layers"]

assert data["width"] == 30
assert data["height"] == 20
assert len(layers) == 1

layer = layers[0]

output_tiles = []

assert layer["type"] == "tilelayer"
for i, tile in enumerate(layer["data"]):
   if tile == 0:
      output_tiles.append(0)
   else:
      # Don't support this because the GBA doesn't support it
      assert not (tile & FLIPPED_DIAG_FLAG), f"Tile at ({i % 30}, {i // 30}) has diagonally flipped flag, which is not supported"
      tile_no = tile & ~(FLIPPED_HORZ_FLAG | FLIPPED_VERT_FLAG | FLIPPED_DIAG_FLAG | FLIPPED_HEX_FLAG)
      tile_no -= 1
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

with open(output_file, 'w') as f:
   output_name = os.path.splitext(os.path.basename(input_file))[0]
   header_guard = output_name.upper()
   f.write(f"#ifndef SCREEN_{header_guard}_HPP\n")
   f.write(f"#define SCREEN_{header_guard}_HPP\n")
   f.write(f"#include <cstdint>\n")
   f.write(f"namespace screens {{\n")
   f.write(f"inline constexpr std::uint16_t {output_name}[]{common.to_cpp_array(output_tiles)};\n")
   f.write(f"}}\n")
   f.write(f"#endif\n")
