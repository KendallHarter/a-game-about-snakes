import yaml
import sys
import json

TEXT_WIDTH = 28
TEXT_HEIGHT = 3

EVENT_COMMANDS = {
   'display_text': 1
}

if len(sys.argv) != 4:
   sys.exit(f"Usage:\n{sys.argv[0]} input_file header_output_file id_output_file")

input_file = sys.argv[1]
header_output_file = sys.argv[2]
id_output_file = sys.argv[3]

with open(input_file) as f:
   events = yaml.safe_load(f)

event_name_to_id = {}
# First event is the null event; put an empty string in there to represent it
events_data = ['']

def to_hex_code(char):
   return f"\\x{char:02x}"

def escape_chars(string: str) -> str:
   return ''.join([to_hex_code(ord(x)) for x in string])

def split_into_text_boxes(string: str) -> list[str]:
   words = string.split(' ')
   to_ret = []
   cur_x = 0
   cur_y = 0
   cur_text = ''
   # TODO: Process newlines in the text
   for word in words:
      assert len(word) <= TEXT_WIDTH, f"{word} too long"
      if cur_x + len(word) + 1 > TEXT_WIDTH:
         cur_x = 0
         cur_y += 1
         if cur_y == TEXT_HEIGHT:
            to_ret.append(cur_text[:])
            cur_y = 0
            cur_text = ''
         else:
            cur_text += '\n'
      else:
         if cur_text != '':
            cur_text += ' '
            cur_x += 1
      cur_text += word
      cur_x += len(word)
   if cur_text != '':
      to_ret.append(cur_text[:])
   return to_ret

def process_event(event):
   event_output = ""
   for event_data in event:
      # If the data ends with a newline it's cuz of some weird processing stuff,
      # so remove it
      if event_data[-1] == '\n':
         event_data = event_data[:-1]
      # Doesn't start with {, this is a textbox
      if event_data[0] != '{':
         for text_box in split_into_text_boxes(event_data):
            event_output += to_hex_code(EVENT_COMMANDS["display_text"])
            event_output += to_hex_code(len(text_box))
            event_output += escape_chars(text_box)
   return event_output

for id, (event_name, event) in enumerate(events.items()):
   event_name_to_id[event_name] = 1 + id
   events_data.append(process_event(event))

with open(header_output_file, 'w') as f:
   # TODO: Make this not hardcoded?
   f.write(f"#ifndef GLOBAL_EVENTS_HPP\n")
   f.write(f"#define GLOBAL_EVENTS_HPP\n")
   f.write(f"#include <cstdint>\n")
   f.write(f"#include <span>\n")
   f.write(f"namespace events {{\n")
   for command, i in EVENT_COMMANDS.items():
      f.write(f"inline constexpr std::uint8_t {command} = {i};\n")
   f.write(f"inline constexpr std::span<const char8_t> data[]{{\n")
   for event in events_data:
      f.write(f'u8"{event}",\n')
   f.write(f"}};\n")
   f.write(f"}}\n")
   f.write(f"#endif\n")

with open(id_output_file, 'w') as f:
   json.dump(event_name_to_id, f)
