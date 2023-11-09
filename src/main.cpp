#include "fmt/core.h"
#include "gba.hpp"

#include "generated/obj_pal0.hpp"

#include <algorithm>

int main()
{
   *gba::bg_palette_addr32(0) = obj_pal0::palette[0];
   *gba::bg_palette_addr16(0) = gba::make_gba_color(0x00, 0xFF, 0x00);
   while (true) {}
}
