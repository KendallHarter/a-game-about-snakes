import yaml
import sys

if len(sys.argv) != 2:
   sys.exit(f'Usage:\n{sys.argv[0]} assets_directory')

assets_dir = sys.argv[1]

with open(f'{assets_dir}/enemies.yaml') as f:
   enemies = yaml.safe_load(f)

seen_files = set()

for enemy_info in enemies.values():
   graphic = enemy_info['graphic']
   seen_files.add(f'{enemy_info["graphic"]}')

print(';'.join(seen_files), end='')

