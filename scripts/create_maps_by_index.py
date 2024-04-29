import sys
import os

if len(sys.argv) <= 2:
   sys.exit(f"Usage:\n{sys.argv[0]} output_loc map_names...")

output_loc = sys.argv[1]
map_names = sys.argv[2:]

with open(output_loc, 'w') as f:
   f.write(f"#ifndef MAPS_BY_INDEX_HPP\n")
   f.write(f"#define MAPS_BY_INDEX_HPP\n")
   for to_include in map_names:
      f.write(f'#include "generated/{to_include}.hpp"\n')
   f.write(f"namespace maps{{\n")
   f.write(f"inline constexpr map_data by_index[]{{\n")
   for map_name in map_names:
      f.write(f"{map_name},")
   f.write(f"}};\n")
   f.write(f"}}\n")
   f.write(f"#endif\n")
