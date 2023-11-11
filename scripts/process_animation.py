import yaml
import sys
import subprocess
import os
import json
import common

if len(sys.argv) < 5 or (len(sys.argv) - 4) % 2 != 0:
   sys.exit(f'Usage:\n{sys.argv[0]} aseprite_loc animation_file hpp_output [input_dir output_dir]...')

aseprite_loc = sys.argv[1]
animation_file = sys.argv[2]
hpp_output = sys.argv[3]
input_output_dirs = [*common.grouped(sys.argv[4:], 2)]

with open(animation_file) as f:
   anim = yaml.safe_load(f)

anim_name = anim['name']
width = anim['size']['width']
height = anim['size']['height']
json_data = None

# Create the PNG files
for input_dir, output_dir in input_output_dirs:
   frame_counts = {}
   files = []

   for file_data in anim['files']:
      assert len(file_data) == 1
      for file_name, data in file_data.items():
         num_frames = data['frames']

      file_loc = f'{input_dir}/{file_name}.aseprite'
      if not os.path.isfile(file_loc):
         sys.exit(f'File "{file_loc}" does not exist')

      frame_counts[file_name] = num_frames
      files.append(file_loc)

   # If input_dir has a slash then remove it
   if input_dir[-1] == '/':
      input_dir = input_dir[:-1]

   base_input_name = os.path.basename(input_dir)

   json_loc = f'{output_dir}/{base_input_name}_{anim_name}.json'
   png_loc = f'{output_dir}/{base_input_name}_{anim_name}.png'

   subprocess.run([
      aseprite_loc,
      '-b', '--format', 'json-hash', '--sheet-type', 'vertical',
      '--data', json_loc,
      '--sheet', png_loc,
      *files]
   )

   with open(json_loc) as f:
      cur_json_data = json.load(f)

   if json_data is None:
      json_data = cur_json_data
   else:
      # Make sure the frame information is the same
      # TODO: Exclude duration?
      assert cur_json_data['frames'] == json_data['frames']

animations = {}

# Finally, process the animation data
for cur_name, anim_data in anim['animations'].items():
   animations[cur_name] = []
   for anim_frame in anim_data:
      animations[cur_name].append({})
      cur_anim = animations[cur_name][-1]

      def set_if_exists(field, default_value):
         if field in anim_frame:
            cur_anim[field] = anim_frame[field]
         else:
            cur_anim[field] = default_value


      set_if_exists('hflip', False)
      set_if_exists('vflip', False)
      set_if_exists('change_palette', False)
      set_if_exists('palette', 0)

      cur_anim['duration'] = anim_frame['duration']
      cur_anim['next_frame'] = anim_frame['next_frame']

      # Convert from an graphic and frame to an offset
      graphic_name = anim_frame['graphic']
      frame = anim_frame['frame']
      loc = json_data['frames'][f'{graphic_name} {frame}.aseprite']['frame']
      offset = (loc['x'] + loc['y'] * loc['w']) / 8
      assert loc['w'] == anim['size']['width'] and loc['h'] == anim['size']['height']
      assert offset == int(offset)
      cur_anim['offset'] = int(offset)

with open(hpp_output, 'w') as f:
   sprite_size = anim['size']['width'] * anim['size']['height'] // 8
   header_guard = cur_name.upper()
   f.write(f'#ifndef ANIMATION_{header_guard}_HPP\n')
   f.write(f'#define ANIMATION_{header_guard}_HPP\n')
   f.write(f'#include "common_classes.hpp"\n')
   f.write(f'namespace animations {{\n')
   for name, animation_frames in animations.items():
      f.write(f'inline constexpr obj_animation_frame {anim_name}_{name}[]{{\n')
      for animation in animation_frames:
         data_field = (
            (animation['palette'] & 0x0F) |
            (animation['vflip'] << 4) |
            (animation['hflip'] << 5) |
            (animation['change_palette'] << 6)
         )
         f.write(f'{{{animation["duration"]}, {data_field}, {sprite_size}, {animation["next_frame"]}, {animation["offset"]}}},\n')
      f.write(f'}};\n')
   f.write(f'}}\n')
   f.write(f'#endif\n')
