#include "gba.hpp"

#include "common.hpp"
#include "globals.hpp"
#include "map_and_events.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/font.hpp"
#include "generated/test_map.hpp"
#include "generated/title.hpp"

// Returns one-past the last sprite object used
int display_sprite_text(int x, int y, int base_obj, const char8_t* to_display) noexcept
{
   int i = 0;
   for (; to_display[i] != u8'\0'; ++i) {
      {
         using namespace gba::obj_opt;
         const auto char_obj = gba::obj{base_obj + i};
         char_obj.set_y_and_attr0(
            y,
            gba::obj_attr0_options{}
               .set(display::enable)
               .set(shape::square)
               .set(colors_pal::c16_p16)
               .set(mode::normal)
               .set(rot_scale::disable));
         char_obj.set_x_and_attr1(
            x + i * 8, gba::obj_attr1_options{}.set(size::s8x8).set(vflip::disable).set(hflip::disable));
         // BG3 obj tiles start at 512
         char_obj.set_tile_and_attr2(
            512 + to_display[i], gba::obj_attr2_options{}.set(palette_num::p0).set(priority::p0));
      }
   }
   return i + base_obj;
}

int main()
{
   gba::set_fast_mode();
   while (true) {
      display_bitmap(bitmap_title);
      // Copy font to objects for displaying options
      gba::dma3_copy(
         std::begin(bg_pal0::font), std::end(bg_pal0::font), gba::base_obj_tile_addr32(gba::lcd_opt::bg_mode::mode_3));
      gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::obj_palette_addr32(0));

      // TODO: Automate this with Git tags?
      const auto start_obj = display_sprite_text(240 - 8 * 6, 160 - 8, 0, u8"v0.1.0");
      const auto continue_obj = display_sprite_text(80, 110, start_obj, u8"Begin game");
      const auto quick_load_obj = display_sprite_text(80, 118, continue_obj, u8"Load game");
      // Since displaying "Quick load" is conditional, do this hackish thing instead
      const auto arrow_obj_num = quick_load_obj + 10;
      if (backup_data.exists()) {
         display_sprite_text(80, 126, quick_load_obj, u8"Quick load");
      }
      // \x05 is the arrow
      display_sprite_text(72, 110, arrow_obj_num, u8"\x05");

      // gba::obj arrow_obj{arrow_obj_num};

      gba::keypad_status keypad;
      keypad.update();
      keypad.update();
      while (!keypad.a_pressed()) {
         keypad.update();
      }

      backup_data.mark_as_existing();
      map_engine::init();
      map_engine::run_map(120, 72, events::map_names::test_map, 0);
      current_data.set_to_zero();
   }
}
