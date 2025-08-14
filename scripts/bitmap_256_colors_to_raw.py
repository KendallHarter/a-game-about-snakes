import cv2
import sys
import common
import itertools

if len(sys.argv) != 4:
   sys.exit(f'Usage: {sys.argv[0]} input_file output_image output_palette')

values = []
colors = {}
image = cv2.imread(sys.argv[1])
output_data = []
assert len(image) == 160
assert len(image[0]) == 240
for row in image:
   for (r, g, b) in row:
      if (r, g, b) not in colors:
         colors[(r, g, b)] = len(colors)
      output_data.append(colors[(r, g, b)])
if len(colors) > 256:
   sys.exit(f'Too many colors: {len(colors)} > 256')
for r, g, b in itertools.product(range(0, 256), range(0, 256), range(0, 256)):
   if len(colors) == 256:
      break
   elif (r, g, b) not in colors:
      colors[(r, g, b)] = len(colors)

with open(sys.argv[2], 'wb') as f:
   for value in common.grouped(output_data, 4):
      a, b, c, d = value
      int_val = (d << 24) | (c << 16) | (b << 8) | (a << 0)
      f.write(int_val.to_bytes(4, 'little'))

with open(sys.argv[3], 'wb') as f:
   for color in sorted(colors.items(), key=lambda x: x[1]):
      f.write(common.make_gba_color(*color[0]).to_bytes(2, 'little'))
