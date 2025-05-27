import sys
import wave
import common
import tempfile
import subprocess

if len(sys.argv) != 7:
   sys.exit(f'Usage: {sys.argv[0]} input_file start_loop_sample end_loop_sample base_midi_note output_name output_file')

input_file = sys.argv[1]
start_loop = int(sys.argv[2])
end_loop = int(sys.argv[3])
base_midi_note = int(sys.argv[4])
output_name = sys.argv[5]
output_file = sys.argv[6]

with wave.open(input_file, 'rb') as f:
   num_frames = f.getnframes()
   sample_rate = f.getframerate()

NUM_FRACTION_BITS = 12

assert num_frames <= (1 << (32 - NUM_FRACTION_BITS)) - 1, f'Sample is too long, must be shorter than or equal to {(1 << NUM_FRACTION_BITS) - 1}'

with tempfile.NamedTemporaryFile('wb+') as f:
   subprocess.run(['sox', '-v', '.95', input_file, '-b', '8', '-c', '1', '-e', 'signed-integer', '-t', 'raw', f.name])
   raw_data = [f'static_cast<std::int8_t>({str(x)})' for x in f.read()[:end_loop]]

base_period = (sample_rate << 12) // 32768

with open(output_file, 'w') as f:
   header_guard = output_name.upper()
   f.write(f'#ifndef SAMPLE_INFO_{header_guard}_HPP\n')
   f.write(f'#define SAMPLE_INFO_{header_guard}_HPP\n')
   f.write(f'#include <cstdint>\n')
   f.write(f'#include <iterator>\n')
   f.write(f'namespace samples::{output_name} {{\n')
   f.write(f'inline constexpr std::int8_t data[]{common.to_cpp_array(raw_data)};\n')
   if base_midi_note == -1:
      for i in range(128):
         f.write(f'{base_period},\n')
   else:
      f.write(f'inline constexpr std::uint32_t step_sizes[]{{\n')
      for i in range(0, base_midi_note):
         f.write(f'{round(base_period / (2 ** ((base_midi_note - i) / NUM_FRACTION_BITS)))},\n')
      f.write(f'{base_period},\n')
      for i in range(base_midi_note + 1, 128):
         f.write(f'{round(base_period * (2 ** ((i - base_midi_note) / NUM_FRACTION_BITS)))},\n')
   f.write(f'}};\n')
   f.write(f'inline constexpr std::uint32_t start_loop = {start_loop << NUM_FRACTION_BITS};\n')
   f.write(f'inline constexpr std::uint32_t end_loop = {end_loop << NUM_FRACTION_BITS};\n')
   f.write(f'}}\n')
   f.write(f'#endif\n')
