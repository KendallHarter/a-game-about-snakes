#include "fmt/core.h"
#include "gba.hpp"

#include "generated/obj_pal0.hpp"

#include <algorithm>

int main()
{
   *gba::bg_palette_addr32(0) = obj_pal0::palette[0];
   gba::lcd.set_options(gba::lcd_options{}.set(gba::lcd_opt::forced_blank::off).set(gba::lcd_opt::display_bg0::on));
   while (true) {}
}
