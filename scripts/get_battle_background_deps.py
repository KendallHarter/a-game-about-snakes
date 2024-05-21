import yaml
import sys

if len(sys.argv) != 2:
   sys.exit(f'Usage:\n{sys.argv[0]} assets_directory')

assets_dir = sys.argv[1]

with open(f'{assets_dir}/battles.yaml') as f:
   battles = yaml.safe_load(f)

seen_files = set()

for battle in battles.values():
   graphic = battle['background']
   seen_files.add(f'{battle["background"]}')

print(';'.join(seen_files), end='')

