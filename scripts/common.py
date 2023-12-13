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
