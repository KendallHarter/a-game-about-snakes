import json
import sys
import os
import common

FLIPPED_HORZ_FLAG = 0x80000000
FLIPPED_VERT_FLAG = 0x40000000
FLIPPED_DIAG_FLAG = 0x20000000
FLIPPED_HEX_FLAG  = 0x10000000

if len(sys.argv) != 5:
   sys.exit(f"Usage:\n{sys.argv[0]} event_file tile_offset input_file output_file")

event_file = sys.argv[1]
tile_offset = int(sys.argv[2])
input_file = sys.argv[3]
output_file = sys.argv[4]

with open(input_file) as f:
   map_info = json.load(f)

with open(event_file) as f:
   events = json.load(f)

# Get the base name of the event
events = {name.split('#')[0]: i for name, i in events.items()}

assert "none" not in events
events["none"] = 0

CLASS_TO_EXPECTED_PROPERTIES = {
   "walker": ["event", "direction", "sprite", "palette_no", "moves", "on_load_event"],
   "chest": ["contents"],
   "trigger": ["event", "on_collision"]
}

def set_properties(to_create, obj, name):
   seen_props = []
   for prop in object["properties"]:
      if prop["value"] == "":
         continue
      seen_props.append(prop["name"])
      if prop["name"] not in CLASS_TO_EXPECTED_PROPERTIES[name]:
         sys.exit(f"Unexpected property {prop['name']} in object {obj['id']} of type {name}")
      setattr(to_create, prop["name"], prop["value"])
   # If these attributes are missing simply set them as false
   if "moves" in CLASS_TO_EXPECTED_PROPERTIES[name]:
      if not hasattr(to_create, "moves"):
         seen_props.append("moves")
         to_create.moves = False
   if "on_collision" in CLASS_TO_EXPECTED_PROPERTIES[name]:
      if not hasattr(to_create, "on_collision"):
         seen_props.append("on_collision")
         to_create.on_collision = False
   if "on_load_event" in CLASS_TO_EXPECTED_PROPERTIES[name]:
      if not hasattr(to_create, "on_load_event"):
         seen_props.append("on_load_event")
         to_create.on_load_event = "none"
   # Some error checking
   if not all((x in seen_props for x in CLASS_TO_EXPECTED_PROPERTIES[name])):
      set_names = set(CLASS_TO_EXPECTED_PROPERTIES[name])
      missing_names = set_names - set(seen_props)
      sys.exit(f"Did not see all expected attributes on object {obj['id']} of type {name}; missing: {missing_names}")
   if "event" in seen_props:
      event_name = to_create.event
      if event_name not in events:
         sys.exit(f"Event {event_name} on object {object['id']} not found")

class walker:
   def __init__(self, obj):
      self.x = round(obj["x"])
      self.y = round(obj["y"])
      set_properties(self, obj, "walker")

   def to_cpp(self):
      return f"{{{self.x}, {self.y}, {events[self.event]}, {events[self.on_load_event]}, {self.palette_no}, {self.moves}, {self.sprite}_walk, animations::walk_{self.direction}_idle}}"

class trigger:
   def __init__(self, obj):
      self.x = round(obj["x"])
      self.y = round(obj["y"])
      # Width and height can be missing; set them to 8 if they are
      if "width" in obj:
         self.width = round(obj["width"])
      else:
         self.width = 8
      if "height" in obj:
         self.height = round(obj["height"])
      else:
         self.height = 8
      set_properties(self, obj, "trigger")

   def to_cpp(self):
      return f"{{{self.x}, {self.y}, {self.width}, {self.height}, {events[self.event]}}}"

class chest:
   def __init__(self, obj):
      self.x = obj["x"]
      self.y = obj["y"]
      set_properties(self, obj, "chest")

   def to_cpp(self):
      # TODO: The "0" is the index of the chest
      return f"{{{self.x}, {self.y}, 0, {self.contents}}}"

width = map_info["width"]
height = map_info["height"]
layers = map_info["layers"]

low_output_tiles = []
high_output_tiles = []
object_layers = []

assert len(layers) >= 3

# Process the two tile layers first
for output_tiles, layer in zip((low_output_tiles, high_output_tiles), layers):
   assert layer["type"] == "tilelayer"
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

# Then process all of the object layers
for layer in layers[2:]:
   assert layer["type"] == "objectgroup"
   object_layers.append([])
   cur_layer = object_layers[-1]
   TYPE_MAPPING = {
      "walker": walker,
      "chest": chest,
      "trigger": trigger
   }
   for object in layer["objects"]:
      seen_props = []
      cur_layer.append(TYPE_MAPPING[object["type"]](object))

output_name = os.path.splitext(os.path.basename(input_file))[0]
header_guard = output_name.upper()
with open(output_file, 'w') as f:
   f.write(f"#ifndef MAP_{header_guard}_HPP\n")
   f.write(f"#define MAP_{header_guard}_HPP\n")
   f.write(f'#include "common_classes.hpp"\n')
   f.write(f'#include "generated/walk.hpp"\n')
   f.write(f'#include "constants.hpp"\n')

   seen_sprites = set()
   for object_layer in object_layers:
      for walk in (x for x in object_layer if type(x) == walker):
         seen_sprites.add(walk.sprite)

   for sprite in seen_sprites:
      sprite_name = sprite.split("::")[1]
      f.write(f'#include "{sprite_name}_walk.hpp"\n')

   f.write(f"namespace maps {{\n")
   event_layers = []
   for i, object_layer in enumerate(object_layers):
      event_layers.append([])
      cur_layer = event_layers[-1]
      def to_cpp(type_, name, list_):
         if list_:
            init_list = common.to_cpp_array([x.to_cpp() for x in list_])
            f.write(f"inline constexpr {type_} {output_name}_{name}_events_{i}[]{init_list};\n")
            if name == "walker":
               f.write(f"static_assert(std::size({output_name}_{name}_events_{i}) < max_num_walkers - 1);\n")
            return f"{output_name}_{name}_events_{i}"
         else:
            return '{}'

      walkers = [x for x in object_layer if type(x) == walker]
      chests = [x for x in object_layer if type(x) == chest]
      collides = [x for x in object_layer if type(x) == trigger and x.on_collision]
      interacts = [x for x in object_layer if type(x) == trigger and not x.on_collision]

      cur_layer.append(to_cpp("walker_event", "walker", walkers))
      cur_layer.append(to_cpp("trigger_event", "collide", collides))
      cur_layer.append(to_cpp("trigger_event", "interact", interacts))
      cur_layer.append(to_cpp("treasure_chests", "chest", chests))

   f.write(f"inline constexpr event_layer {output_name}_events[]{common.to_cpp_array(event_layers)};\n")
   f.write(f"inline constexpr std::uint16_t {output_name}_raw_tiles_low[]{common.to_cpp_array(low_output_tiles)};\n")
   f.write(f"inline constexpr std::uint16_t {output_name}_raw_tiles_high[]{common.to_cpp_array(high_output_tiles)};\n")
   f.write(f"inline constexpr map_data {output_name}{{{width}, {height}, "
           f"{output_name}_raw_tiles_low, {output_name}_raw_tiles_high, {output_name}_events}};\n")
   f.write(f"}}\n")
   f.write(f"#endif\n")
