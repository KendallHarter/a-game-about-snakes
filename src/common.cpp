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
   text_loc[x + y * 32] = 1;
   for (int i = 0; i < width - 1; ++i) {
      text_loc[x + y * 32 + 1 + i] = 2;
   }
   text_loc[x + y * 32 + width] = 3;
   for (int i = 0; i < 2; ++i) {
      text_loc[x + (y + 1 + i) * 32] = 4;
      for (int i2 = 0; i2 < height; ++i2) {
         text_loc[x + (y + 1 + i) * 32 + 1 + i2] = ' ';
      }
      text_loc[x + (y + 1 + i) * 32 + width] = 20;
   }
   text_loc[x + (y + height - 1) * 32] = 17;
   for (int i = 0; i < 4; ++i) {
      text_loc[x + (y + height - 1) * 32 + 1 + i] = 18;
   }
   text_loc[x + (y + height - 1) * 32 + width] = 19;
}
