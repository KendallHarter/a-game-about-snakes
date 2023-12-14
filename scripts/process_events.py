import yaml
import sys
import json

TEXT_WIDTH = 28
TEXT_HEIGHT = 3

if len(sys.argv) != 4:
   sys.exit(f"Usage:\n{sys.argv[0]} input_file start_event_number output_file")

input_file = sys.argv[1]
start_event = int(sys.argv[2], base=0)
output_file = sys.argv[3]

with open(input_file) as f:
   events = yaml.safe_load(f)

event_name_to_id = {}

for id, (event_name, event) in enumerate(events.items()):
   event_name_to_id[event_name] = 1 + id + start_event

with open(output_file, 'w') as f:
   json.dump(event_name_to_id, f)
