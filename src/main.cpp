#include "fmt/core.h"
#include "gba.hpp"

#include "animation.hpp"
#include "common_classes.hpp"

#include "generated/obj_pal0.hpp"
#include "generated/snake_walk.hpp"
#include "generated/walk.hpp"

#include <algorithm>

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

   const auto snake_obj = gba::obj{0};
   gba::keypad_status keypad;
   obj_animation_handler handler{snake_obj, 0, animations::walk_down, obj_pal0::snake_walk};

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
            handler.change_animation(snake_obj, animations::walk_up);
         }
         y_change = -1;
      }
      else if (keypad.down_held()) {
         if (x_change == 0 || y_change == -1) {
            handler.change_animation(snake_obj, animations::walk_down);
         }
         y_change = 1;
      }
      else {
         y_change = 0;
      }
      if (keypad.left_held()) {
         if (y_change == 0 || x_change == 1) {
            handler.change_animation(snake_obj, animations::walk_left);
         }
         x_change = -1;
      }
      else if (keypad.right_held()) {
         if (y_change == 0 || x_change == -1) {
            handler.change_animation(snake_obj, animations::walk_right);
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
