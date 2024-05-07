#include "common.hpp"

#include "constants.hpp"

#include "generated/game_over.hpp"

#include <iterator>

void disable_all_sprites() noexcept
{
   for (int i = 0; i < 128; ++i) {
      using namespace gba::obj_opt;
      gba::obj{i}.set_attr0(gba::obj_attr0_options{}.set(display::disable).set(rot_scale::disable));
   }
}

void wait_one_frame() noexcept
{
   while (gba::in_vblank()) {}
   while (!gba::in_vblank()) {}
}

void copy_screen(const std::uint16_t (&screen)[600], gba::bg_opt::screen_base_block loc) noexcept
{
   for (int y = 0; y < screen_height / 8; ++y) {
      const auto start = std::begin(screen) + y * (screen_width / 8);
      const auto offset = screen_width / 8;
      const auto bg_offset = y * 32;
      gba::dma3_copy(start, start + offset, gba::bg_screen_loc16(loc) + bg_offset);
   }
};

void clear_screen(gba::bg_opt::screen_base_block loc) noexcept
{
   const auto start = gba::bg_screen_loc32(loc);
   const auto size = (256 / 8) * (256 / 8) / 2;
   std::fill(start, start + size, 0);
};

void draw_text_box(gba::bg_opt::screen_base_block loc, int x, int y, int width, int height) noexcept
{
   // This is ugly, but it works
   const auto text_loc = gba::bg_screen_loc16(loc);

   // draw top of text box
   text_loc[x + y * 32] = message_box::top_left;
   for (int x_off = 0; x_off < width - 2; ++x_off) {
      text_loc[x + y * 32 + 1 + x_off] = message_box::top_middle;
   }
   text_loc[x + y * 32 + width - 1] = message_box::top_right;

   // draw the middle of the box
   for (int y_off = 0; y_off < height - 2; ++y_off) {
      text_loc[x + (y + 1 + y_off) * 32] = message_box::side_left;
      for (int x_off = 0; x_off < width - 2; ++x_off) {
         text_loc[x + (y + 1 + y_off) * 32 + 1 + x_off] = ' ';
      }
      text_loc[x + (y + 1 + y_off) * 32 + width - 1] = message_box::side_right;
   }

   // draw the bottom of the box
   text_loc[x + (y + height - 1) * 32] = message_box::bottom_left;
   for (int x_off = 0; x_off < width - 2; ++x_off) {
      text_loc[x + (y + height - 1) * 32 + 1 + x_off] = message_box::bottom_middle;
   }
   text_loc[x + (y + height - 1) * 32 + width - 1] = message_box::bottom_right;
}

void display_bitmap(const uint32_t (&bitmap)[19200]) noexcept
{
   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(
         gba::lcd_options{}.set(bg_mode::mode_3).set(display_bg2::on).set(display_obj::on).set(forced_blank::off));
      // We don't need to worry about the scroll because mode 3 ignores it
   }
   disable_all_sprites();
   gba::dma3_copy(std::begin(bitmap), std::end(bitmap), gba::bg_char_tile_loc32(0));
}

void do_game_over() noexcept
{
   display_bitmap(bitmap_game_over);
   gba::keypad_status keypad;
   // update keypad twice so a_pressed is always false to start with
   keypad.update();
   keypad.update();
   // Returning here should always return to the title (unless something weird happens)
   // so can just return if the soft reset keys are held
   while (!keypad.a_pressed() && !keypad.soft_reset_buttons_held()) {
      keypad.update();
   }
}
