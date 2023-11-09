import cv2
import sys
import common

if len(sys.argv) != 3:
   sys.exit(f'Usage: {sys.argv[0]} input_file output_file')

values = []
image = cv2.imread(sys.argv[1])
assert len(image) == 160
for row in image:
   assert len(row) == 240
   for (r1, g1, b1), (r2, g2, b2) in common.grouped(row, 2):
      color1 = common.make_gba_color(r1, g1, b1)
      color2 = common.make_gba_color(r2, g2, b2)
      values.append((color2 << 16) | color1)

with open(sys.argv[2], 'wb') as f:
   for value in values:
      f.write(value.to_bytes(4, 'little'))
