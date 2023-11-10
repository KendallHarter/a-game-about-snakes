#include "fmt/core.h"
#include "gba.hpp"

#include "animation.hpp"
#include "common_classes.hpp"

#include "generated/obj_pal0.hpp"

#include <algorithm>

// Quick 'n' dirty way to append data
template<std::size_t... N>
consteval std::array<std::uint32_t, (N + ...)> append_arrays(const std::uint32_t (&... arrays)[N])
{
   std::array<std::uint32_t, (N + ...)> to_ret;
   auto copy_array = [copy_to = to_ret.begin()](const auto& copy_from) mutable {
      copy_to = std::ranges::copy(copy_from, copy_to).out;
   };
   (copy_array(arrays), ...);
   return to_ret;
}

// Append all the data to make one big sprite sheet
constexpr auto sprite_data = append_arrays(obj_pal0::snake_back, obj_pal0::snake_front, obj_pal0::snake_side);

// Manually create animation data as an example
constexpr obj_animation_frame back_animation[]{
   {.duration = 6, .various_data = 0, .sprite_size = 16, .next_frame = 1, .graphic_offset = 0},
   {.duration = 6, .various_data = 0, .sprite_size = 16, .next_frame = 0, .graphic_offset = 16}};

constexpr obj_animation_frame right_animation[]{
   {.duration = 6, .various_data = 0, .sprite_size = 16, .next_frame = 1, .graphic_offset = 16 * 4},
   {.duration = 6, .various_data = 0, .sprite_size = 16, .next_frame = 0, .graphic_offset = 16 * 5}};

constexpr obj_animation_frame left_animation[]{
   {.duration = 6, .various_data = 0b0010'0000, .sprite_size = 16, .next_frame = 1, .graphic_offset = 16 * 4},
   {.duration = 6, .various_data = 0b0010'0000, .sprite_size = 16, .next_frame = 0, .graphic_offset = 16 * 5}};

constexpr obj_animation_frame front_animation[]{
   {.duration = 6, .various_data = 0, .sprite_size = 16, .next_frame = 1, .graphic_offset = 16 * 2},
   {.duration = 6, .various_data = 0, .sprite_size = 16, .next_frame = 0, .graphic_offset = 16 * 3}};

int main()
{
   gba::set_fast_mode();

   // Copy palette in
   gba::dma3_copy(std::begin(obj_pal0::palette), std::end(obj_pal0::palette), gba::obj_palette_addr32(0));
   // Set the background to be red so things are more distinguishable
   *gba::bg_palette_addr16(0) = gba::make_gba_color(0xFF, 0x00, 0x00);

   gba::lcd.set_options(gba::lcd_options{}
                           .set(gba::lcd_opt::forced_blank::off)
                           .set(gba::lcd_opt::display_bg2::on)
                           .set(gba::lcd_opt::bg_mode::mode_0)
                           .set(gba::lcd_opt::display_obj::on)
                           .set(gba::lcd_opt::obj_char_mapping::one_dimensional));

   for (int i = 0; i < 128; ++i) {
      gba::obj{i}.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
   }

   gba::obj{0}.set_attr0(
      gba::obj_attr0_options{}.set(gba::obj_opt::display::enable).set(gba::obj_opt::shape::vertical));
   gba::obj{0}.set_attr1(gba::obj_attr1_options{}.set(gba::obj_opt::size::v8x16));

   // Copy the sprite data in
   gba::dma3_copy(sprite_data.data(), sprite_data.data() + back_animation[0].sprite_size, gba::base_obj_tile_addr32(0));

   const auto snake_obj = gba::obj{0};
   gba::keypad_status keypad;
   obj_animation_handler handler{snake_obj, 0, back_animation, sprite_data.data()};

   int x = 0;
   int y = 0;
   int x_change = 0;
   int y_change = 0;
   while (true) {
      while (!gba::in_vblank()) {}
      while (gba::in_vblank()) {}

      keypad.update();

      if (keypad.up_held()) {
         if (x_change == 0 || y_change == 1) {
            handler.change_animation(snake_obj, back_animation);
         }
         y_change = -1;
      }
      else if (keypad.down_held()) {
         if (x_change == 0 || y_change == -1) {
            handler.change_animation(snake_obj, front_animation);
         }
         y_change = 1;
      }
      else {
         y_change = 0;
      }
      if (keypad.left_held()) {
         if (y_change == 0 || x_change == 1) {
            handler.change_animation(snake_obj, left_animation);
         }
         x_change = -1;
      }
      else if (keypad.right_held()) {
         if (y_change == 0 || x_change == -1) {
            handler.change_animation(snake_obj, right_animation);
         }
         x_change = 1;
      }
      else {
         x_change = 0;
      }

      x += x_change;
      y += y_change;

      snake_obj.set_loc(x, y);
      if (x_change != 0 || y_change != 0) {
         handler.step_animation(snake_obj);
      }
   }
}
