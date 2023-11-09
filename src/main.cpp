#include "fmt/core.h"
#include "gba.hpp"

#include <algorithm>

int main()
{
   *gba::bg_palette_addr16(0) = gba::make_gba_color(0xFF, 0x00, 0x00);
   gba::lcd.set_options(gba::lcd_options{}.set(gba::lcd_opt::forced_blank::off).set(gba::lcd_opt::display_bg0::on));
   while (true) {}
}
