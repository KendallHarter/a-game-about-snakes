import yaml
import sys

if len(sys.argv) != 2:
   sys.exit(f'Usage:\n{sys.argv[0]} assets_directory')

assets_dir = sys.argv[1]

with open(f'{assets_dir}/skills.yaml') as f:
   skills = yaml.safe_load(f)

seen_files = set()
for data in skills.values():
   if 'anim' in data:
      seen_files.add(data['anim'])

print(';'.join(seen_files), end='')
