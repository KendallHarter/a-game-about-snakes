import sys
import common

if len(sys.argv) != 5:
   sys.exit(f'Usage:\n{sys.argv[0]} data_file variable_name num_bits file_to_save_to')

data_file = sys.argv[1]
variable_name = sys.argv[2]
num_bits = int(sys.argv[3])
save_file = sys.argv[4]

assert num_bits == 8 or num_bits == 16 or num_bits == 32

byte_size = num_bits // 8

with open(data_file, 'rb') as f:
   raw_data = f.read()

assert len(raw_data) % byte_size == 0

data = []

match byte_size:
   case 1:
      data = [str(x) for x in raw_data]
   case 2:
      for low, high in common.grouped(raw_data, 2):
         value = (high << 8) | low
         data.append(value)
   case 4:
      for a, b, c, d in common.grouped(raw_data, 4):
         value = (d << 24) | (c << 16) | (b << 8) | a
         data.append(value)

with open(save_file, 'w') as f:
   header_guard = variable_name.upper()
   f.write(f'#ifndef {header_guard}_HPP\n')
   f.write(f'#define {header_guard}_HPP\n')
   f.write(f'#include <cstdint>\n')
   f.write(f'inline constexpr std::uint{num_bits}_t {variable_name}[]{common.to_cpp_array(data)};\n')
   f.write(f'#endif\n')
