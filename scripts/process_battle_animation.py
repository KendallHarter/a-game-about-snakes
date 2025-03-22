import sys
import json
import common
from PIL import Image

if len(sys.argv) != 8:
   sys.exit(f"Usage: {sys.argv[0]} animation_json anim_name assets_dir graphic_name palette_name png_output output_header")

animation_input = sys.argv[1]
anim_name = sys.argv[2]
assets_dir = sys.argv[3]
graphic_hpp = sys.argv[4]
palette_hpp = sys.argv[5]
output_graphic = sys.argv[6]
output_loc = sys.argv[7]

with open(animation_input) as f:
   data = json.load(f)

# Gather up frame image information
frame_image_list = []
for frame in data["frames"]:
   if frame["image_name"] not in frame_image_list and len(frame["image_name"]) > 0:
      frame_image_list.append(frame["image_name"])

# Write out all images vertically
imgs = [Image.open(f'{assets_dir}/battle_animations/{anim_name}/{x}') for x in frame_image_list]
new_img = Image.new("RGBA", (32, 32 * len(frame_image_list)))

y = 0
for img in imgs:
   new_img.paste(img, (0, y))
   y += img.height

new_img.save(output_graphic)

# If keyframes are empty convert them to use them to use the most recent one
cur_img = data["frames"][0]["image_name"]
for frame in data["frames"]:
   if len(frame["image_name"]) == 0:
      frame["image_name"] = cur_img
   else:
      cur_img = frame["image_name"]

with open(output_loc, 'w') as f:
   guard = anim_name.upper()
   f.write(f'#ifndef BATTLE_ANIMATION_{guard}_HPP\n')
   f.write(f'#define BATTLE_ANIMATION_{guard}_HPP\n')
   f.write(f'#include "common_classes.hpp"\n')
   f.write(f'#include "generated/{graphic_hpp}.hpp"\n')
   f.write(f'#include "generated/{palette_hpp}.hpp"\n')
   f.write(f'namespace battle_animations {{\n')
   f.write(f'inline constexpr battle_anim_keyframe {anim_name}_keyframes[]{{\n')
   for frame in data["frames"]:
      f.write(f'''{{
         .frame_graphics = {frame_image_list.index(frame["image_name"])},
         .duration = {frame["length"]},
         .delta_x = {frame["delta_x"]},
         .delta_y = {frame["delta_y"]}
      }},\n''')
   f.write(f'}};\n')
   f.write(f'inline constexpr battle_anim {anim_name}{{\n')
   f.write(f'.enemy_start_x_offset = {data["enemy_x"]},\n')
   f.write(f'.enemy_start_y_offset = {data["enemy_y"]},\n')
   f.write(f'.player_start_x_offset = {data["player_x"]},\n')
   f.write(f'.player_start_y_offset = {data["player_y"]},\n')
   f.write(f'.palette = std::to_array({anim_name}::palette),\n')
   f.write(f'.graphics = {anim_name}::graphic,\n')
   f.write(f'.keyframes = {anim_name}_keyframes\n')
   f.write(f'}};\n')
   f.write(f'}}\n')
   f.write(f'#endif\n')
