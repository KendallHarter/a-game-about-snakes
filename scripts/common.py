from typing import Iterable, Tuple, TypeVar
import sys
from font_mapping import FONT_MAPPING

def to_cpp_array(a_list: list) -> str:
   return str(a_list).replace("[", "{").replace("]", "}").replace("'", "").replace("True", "true").replace("False", "false")

def make_gba_color(r: int, g: int, b: int) -> int:
   def conv(val):
      low_val = 0.0
      return int(low_val + round((31.0 - low_val) * val / 255.0))

   return (conv(r) << 10) + (conv(g) << 5) + (conv(b) << 0)

# https://stackoverflow.com/a/5389547
T = TypeVar("T")

def grouped(iterable: Iterable[T], n: int) -> Iterable[Tuple[T, ...]]:
   return zip(*[iter(iterable)] * n)

# First is the name, then the parameters are the unsigned byte width
# If "skill" is used instead, it's the name of a skill
# If "stat" is used, then it's a stat name instead
AI_COMMAND_LIST = (
   ('reset_ai',),
   ('jump', 2),
   ('set_target_to_self',),
   ('set_target_to_random_enemy', 'skill'),
   ('set_target_to_random_player', 'skill'),
   ('set_target_to_random', 'skill'),
   ('use_skill', 'skill'),
   ('show_text', 1),
   ('if_rand_percent_else', 1, 2),
   ('if_stat_less_else', 'stat', 2, 2),
   ('if_hp_percent_less_else', 1, 2),
)

SKILL_SIZE = 1

def to_hex_code(char):
   assert 0 <= char <= 255
   return f"\\x{char:02x}"

def escape_chars(string: str) -> str:
   return ''.join([to_hex_code(ord(x)) for x in string])

def format_var_width_text(text: str, text_widths: list[int], pixel_width: int, tile_height: int) -> list[list[str]]:
   pages = []
   pages.append([])
   cur_page = pages[-1]
   x = 0
   y = 0
   cur_page.append([])
   cur_line = cur_page[-1]
   for word in text.split(' '):
      if cur_line != []:
         cur_line.append(' ')
         x += text_widths[FONT_MAPPING[' ']]
      first_line = True
      for line in word.splitlines():
         word_width = 0
         if not first_line:
            x = 0
            y += 1
            if y == tile_height:
               y = 0
               pages.append([])
               cur_page = pages[-1]
               cur_page.append([])
               if len(cur_line) > 0 and cur_line[-1] == ' ':
                  cur_line.pop()
               cur_line = cur_page[-1]
            else:
               cur_page.append([])
               if len(cur_line) > 0 and cur_line[-1] == ' ':
                  cur_line.pop()
               cur_line = cur_page[-1]
         first_line = False
         for c in line:
            if c not in FONT_MAPPING:
               sys.exit(f'Illegal character "{c}" in line "{line}"')
            word_width += text_widths[FONT_MAPPING[c]]
         if word_width > pixel_width:
            sys.exit(f'Word "{line}" is too long ({word_width} / {pixel_width})')
         if x + word_width > pixel_width:
            x = 0
            y += 1
            if y == tile_height:
               y = 0
               pages.append([])
               cur_page = pages[-1]
               cur_page.append([])
               if len(cur_line) > 0 and cur_line[-1] == ' ':
                  cur_line.pop()
               cur_line = cur_page[-1]
            else:
               cur_page.append([])
               if len(cur_line) > 0 and cur_line[-1] == ' ':
                  cur_line.pop()
               cur_line = cur_page[-1]
         cur_line += line
         x += word_width

   if cur_page == []:
      del pages[-1]

   return pages
