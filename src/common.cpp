#include "common.hpp"

#include "constants.hpp"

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
   text_loc[x + y * 32] = 1;
   for (int x_off = 0; x_off < width - 2; ++x_off) {
      text_loc[x + y * 32 + 1 + x_off] = 2;
   }
   text_loc[x + y * 32 + width - 1] = 3;

   // draw the middle of the box
   for (int y_off = 0; y_off < height - 2; ++y_off) {
      text_loc[x + (y + 1 + y_off) * 32] = 4;
      for (int x_off = 0; x_off < width - 2; ++x_off) {
         text_loc[x + (y + 1 + y_off) * 32 + 1 + x_off] = ' ';
      }
      text_loc[x + (y + 1 + y_off) * 32 + width - 1] = 20;
   }

   // draw the bottom of the box
   text_loc[x + (y + height - 1) * 32] = 17;
   for (int x_off = 0; x_off < width - 2; ++x_off) {
      text_loc[x + (y + height - 1) * 32 + 1 + x_off] = 18;
   }
   text_loc[x + (y + height - 1) * 32 + width - 1] = 19;
}
