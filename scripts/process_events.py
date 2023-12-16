import yaml
import sys
import json
import common

TEXT_WIDTH = 28
TEXT_HEIGHT = 3

# First element is the id of the command
# Other elements are the size of the inputs in bytes, negative if it is signed
EVENT_COMMANDS = {
   "display_text": (1, 1),
   "erase_self": (2,),
   "move_player": (3, -1, -1, 1),
   "move_self": (4, -1, -1, 1),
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
      assert '\n' not in word, "Newlines are not supported"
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

def process_event(event_name, event):
   event_output = ""
   for event_data in event:
      # If the data ends with a newline it's cuz of some weird processing stuff,
      # so remove it
      if event_data[-1] == '\n':
         event_data = event_data[:-1]
      # Doesn't start with {, this is a textbox
      if event_data[0] != '{':
         for text_box in split_into_text_boxes(event_data):
            event_output += to_hex_code(EVENT_COMMANDS["display_text"][0])
            event_output += to_hex_code(len(text_box))
            event_output += escape_chars(text_box)
      else:
         end_command = event_data.index('}')
         command = event_data[1:end_command]
         if command not in EVENT_COMMANDS:
            sys.exit(f"Illegal command {command} in event {event_name}")
         event_output += to_hex_code(EVENT_COMMANDS[command][0])
         num_args = len(EVENT_COMMANDS[command]) - 1
         if num_args > 0:
            assert event_data[end_command + 1] == '('
            end_args = event_data.index(')')
            args = event_data[end_command + 2:end_args].split(',')
            assert len(args) == num_args
            for arg, arg_info in zip(args, EVENT_COMMANDS[command][1:]):
               if type(arg_info) == int:
                  arg_val = int(arg)
                  if arg_info < 0:
                     max_value = (1 << (abs(8 * arg_info) - 1)) - 1
                     min_value = -(1 << (abs(8 * arg_info) - 1))
                  else:
                     max_value = (1 << (8 * arg_info)) - 1
                     min_value = 0
                  assert min_value <= arg_val <= max_value
                  # Adjust negative values to be positive for output
                  if arg_val < 0:
                     arg_val = (1 << abs(8 * arg_info)) - ~arg_val - 1
                  for i in range(abs(arg_info)):
                     output_val = (arg_val >> (i * 8)) & 0xFF
                     event_output += to_hex_code(output_val)

   return event_output

for id, (event_name, event) in enumerate(events.items()):
   event_name_to_id[event_name] = 1 + id
   events_data.append(process_event(event_name, event))

with open(header_output_file, 'w') as f:
   # TODO: Make this not hardcoded?
   f.write(f"#ifndef GLOBAL_EVENTS_HPP\n")
   f.write(f"#define GLOBAL_EVENTS_HPP\n")
   f.write(f"#include <cstdint>\n")
   f.write(f"#include <span>\n")
   f.write(f"#include <tuple>\n")
   f.write(f'#include "common_classes.hpp"\n')
   f.write(f"namespace events {{\n")
   f.write(f"template<std::uint8_t> struct get_args_struct;\n")
   for command, i in EVENT_COMMANDS.items():
      f.write(f"inline constexpr std::uint8_t {command} = {i[0]};\n")
      f.write(f"template<> struct get_args_struct<{i[0]}> {{\n")
      f.write(f"auto operator()(auto& i, std::span<const char8_t> event) const noexcept {{\n")
      offset = 1
      for arg_no, arg in enumerate(i[1:]):
         if type(arg) == int:
            template = "uint_width"
            if arg > 0:
               template = "int_width"
            if abs(arg) == 1:
               f.write(f"const {template}<{abs(arg)}> arg{arg_no} = event[i + {offset}];\n")
               offset += 1
            else:
               f.write(f"const {template}<{abs(arg)}> arg{arg_no} = (event[i + {offset}] << 8) | (event[i + {offset} + 1] << 0);\n")
               offset += 2
      f.write(f"i += {len(i[1:])};\n")
      f.write(f"return std::make_tuple(\n")
      comma = ''
      for arg_no, arg in enumerate(i[1:]):
         f.write(f"{comma}arg{arg_no}\n")
         comma = ','
      f.write(f");\n")
      f.write(f"}}\n")
      f.write(f"}};\n")
   f.write(f"template<std::uint8_t I> inline constexpr auto get_args = get_args_struct<I>{{}};\n")
   for i, event in enumerate(events_data):
      if len(event) > 0:
         grouped = common.grouped(event, 4)
         hex_seqs = ["u8'" + "".join(x) + "'" for x in grouped]
         f.write(f"inline constexpr char8_t event{i}_data[]{{{','.join(hex_seqs)}}};\n")
   f.write(f"inline constexpr std::span<const char8_t> data[]{{\n")
   for i, event in enumerate(events_data):
      if len(event) == 0:
         f.write(f'{{}},\n')
      else:
         f.write(f"event{i}_data,\n")
   f.write(f"}};\n")
   f.write(f"}}\n")
   f.write(f"#endif\n")

with open(id_output_file, 'w') as f:
   json.dump(event_name_to_id, f)
