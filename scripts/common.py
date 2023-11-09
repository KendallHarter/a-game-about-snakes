def to_cpp_array(a_list: list) -> str:
   return str(a_list).replace("[", "{").replace("]", "};")

def make_gba_color(r, g, b):
   def conv(val):
      low_val = 0
      return int(low_val + round((31 - low_val) * val / 255))

   return (conv(r) << 10) + (conv(g) << 5) + (conv(b) << 0)
