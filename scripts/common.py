from typing import Iterable, Tuple, TypeVar

def to_cpp_array(a_list: list) -> str:
   return str(a_list).replace("[", "{").replace("]", "}").replace("'", "").replace("True", "true").replace("False", "false")

def make_gba_color(r: int, g: int, b: int) -> int:
   def conv(val):
      low_val = 0
      return int(low_val + round((31 - low_val) * val / 255))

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
