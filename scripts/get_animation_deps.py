import yaml
import sys
import os

if len(sys.argv) < 3:
   sys.exit(f'Usage:\n{sys.argv[0]} animation_file input_dirs...')

animation_file = sys.argv[1]
input_dirs = sys.argv[2:]

with open(animation_file) as f:
   anim = yaml.safe_load(f)

input_files = []

for input_dir in input_dirs:
   for file_data in anim['files']:
      assert len(file_data) == 1
      for file_name in file_data.keys():
         pass
      input_files.append(os.path.realpath(f'{input_dir}/{file_name}.aseprite'))

print(';'.join(input_files), end='')
