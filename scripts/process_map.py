import json
import sys
import os
import common

FLIPPED_HORZ_FLAG = 0x80000000
FLIPPED_VERT_FLAG = 0x40000000
FLIPPED_DIAG_FLAG = 0x20000000
FLIPPED_HEX_FLAG  = 0x10000000

if len(sys.argv) != 6:
   sys.exit(f"Usage:\n{sys.argv[0]} event_file global_event_file tile_offset input_file output_file")

event_file = sys.argv[1]
global_event_file = sys.argv[2]
tile_offset = int(sys.argv[3])
input_file = sys.argv[4]
output_file = sys.argv[5]

with open(input_file) as f:
   map_info = json.load(f)

width = map_info["width"]
height = map_info["height"]
layers = map_info["layers"]

low_output_tiles = []
high_output_tiles = []
object_layer = []

with open(event_file) as f:
   events = json.load(f)

with open(global_event_file) as f:
   global_events = json.load(f)

for output_tiles, layer in zip((low_output_tiles, high_output_tiles, object_layer), layers):
   if layer["type"] == "tilelayer":
      assert output_tiles is not object_layer
      for tile in layer["data"]:
         if tile == 0:
            output_tiles.append(0)
         else:
            # Don't support this because the GBA doesn't support it
            assert not (tile & FLIPPED_DIAG_FLAG)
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
   elif layer["type"] == "objectgroup":
      REQUIRED_PROPERTIES = ["event"]
      CLASS_TO_EXPECTED_PROPERITES = {
         "walker": ["direction", "sprite", "palette_no", "moves"],
         "chest": ["contents"],
         "trigger": ["on_collision"]
      }
      assert output_tiles is object_layer
      for object in layer["objects"]:
         seen_props = []
         if object["type"] not in CLASS_TO_EXPECTED_PROPERITES:
            sys.exit(f"Unexpected class {object['type']} on object {object['id']} (expected: {CLASS_TO_EXPECTED_PROPERITES.keys()})")
         for prop in object["properties"]:
            if prop["name"] != "":
               seen_props.append(prop["name"])
            match prop["name"]:
               case "event":
                  event_name = prop["value"]
                  if event_name in global_events and event_name in events:
                     sys.exit(f"Event {event_name} on object {object['id']} is in both global events and map events")
                  if event_name not in global_events and event_name not in events:
                     sys.exit(f"Event {event_name} on object {object['id']} not found")
               case "direction":
                  pass
               case "sprite":
                  pass
               case "palette_no":
                  pass
               case "moves":
                  pass
               case "contents":
                  pass
               case "on_collision":
                  pass
               case "on_load_event":
                  pass
               case _:
                  sys.exit(f"Unexpected event property {prop} on object {object['id']}")
         # if any((x in seen_props for x in ANIM_PROPERTIES)):
         #    if not all((x in seen_props for x in ANIM_PROPERTIES)):
         #       sys.exit(f"At least one of, but not all of {ANIM_PROPERTIES} supplied on object {object['id']}")
         for required in REQUIRED_PROPERTIES:
            if required not in seen_props:
               sys.exit(f"Required property {required} not found on object {object['id']}")


output_name = os.path.splitext(os.path.basename(input_file))[0]
header_guard = output_name.upper()
with open(output_file, 'w') as f:
   f.write(f"#ifndef MAP_{header_guard}_HPP\n")
   f.write(f"#define MAP_{header_guard}_HPP\n")
   f.write(f'#include "common_classes.hpp"\n')
   f.write(f"namespace maps {{\n")
   # Temporary "no events"
   # f.write(f"inline constexpr walker_event {output_name}_walkers[]{{}};\n")
   # f.write(f"inline constexpr trigger_event {output_name}_trigger_events[]{{}};\n")
   # f.write(f"inline constexpr event_layer {output_name}_events[]{{{{"
   #         f"{output_name}_walkers, {output_name}_trigger_events, {output_name}_trigger_events}}}};\n")
   f.write(f"inline constexpr event_layer {output_name}_events[]{{{{ {{}}, {{}}, {{}} }}}};\n")
   f.write(f"inline constexpr std::uint16_t {output_name}_raw_tiles_low[]{common.to_cpp_array(low_output_tiles)}\n")
   f.write(f"inline constexpr std::uint16_t {output_name}_raw_tiles_high[]{common.to_cpp_array(high_output_tiles)}\n")
   f.write(f"inline constexpr map_data {output_name}{{{width}, {height}, "
           f"{output_name}_raw_tiles_low, {output_name}_raw_tiles_high, {output_name}_events}};\n")
   f.write(f"}}\n")
   f.write(f"#endif\n")
