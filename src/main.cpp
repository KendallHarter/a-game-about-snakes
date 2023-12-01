#include "gba.hpp"

#include "animation.hpp"
#include "common_classes.hpp"
#include "static_vector.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/font.hpp"
#include "generated/obj_pal0.hpp"
#include "generated/snake_walk.hpp"
#include "generated/test_map.hpp"
#include "generated/test_tileset.hpp"
#include "generated/walk.hpp"

#include <algorithm>
#include <format>
#include <random>
#include <ranges>
#include <utility>

struct walker {
   int x;
   int y;
   int x_change;
   int y_change;
   int prev_x_change;
   int prev_y_change;
   obj_animation_handler handler;
};

void walk_handler(walker& to_walk, gba::obj obj) noexcept
{
   if (to_walk.x_change == 0 && to_walk.y_change == 0) {
      constexpr std::array<std::pair<const obj_animation_frame*, const obj_animation_frame*>, 4> idle_mapping{
         {{animations::walk_left, animations::walk_left_idle},
          {animations::walk_right, animations::walk_right_idle},
          {animations::walk_down, animations::walk_down_idle},
          {animations::walk_up, animations::walk_up_idle}}};
      for (const auto& [from, to] : idle_mapping) {
         if (to_walk.handler.current_animation() == from) {
            to_walk.handler.change_animation(obj, to);
         }
      }
   }

   if (to_walk.y_change < 0) {
      if (to_walk.prev_x_change == 0 || to_walk.prev_y_change > 0) {
         to_walk.handler.change_animation(obj, animations::walk_up);
      }
   }
   else if (to_walk.y_change > 0) {
      if (to_walk.prev_x_change == 0 || to_walk.prev_y_change < 0) {
         to_walk.handler.change_animation(obj, animations::walk_down);
      }
   }
   if (to_walk.x_change < 0) {
      if (to_walk.prev_y_change == 0 || to_walk.prev_x_change > 0) {
         to_walk.handler.change_animation(obj, animations::walk_left);
      }
   }
   else if (to_walk.x_change > 0) {
      if (to_walk.prev_y_change == 0 || to_walk.prev_x_change < 0) {
         to_walk.handler.change_animation(obj, animations::walk_right);
      }
   }

   to_walk.x += to_walk.x_change;
   to_walk.y += to_walk.y_change;
   to_walk.prev_x_change = to_walk.x_change;
   to_walk.prev_y_change = to_walk.y_change;

   obj.set_loc(to_walk.x, to_walk.y);
   to_walk.handler.step_animation(obj);
}

int main()
{
   gba::set_fast_mode();

   // Copy palettes in
   gba::dma3_copy(std::begin(obj_pal0::palette), std::end(obj_pal0::palette), gba::obj_palette_addr32(0));
   gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::bg_palette_addr32(0));
   // Copy map tiles in
   gba::dma3_copy(std::begin(bg_pal0::font), std::end(bg_pal0::font), gba::bg_char_tile_loc32(0));
   gba::dma3_copy(std::begin(bg_pal0::test_tileset), std::end(bg_pal0::test_tileset), gba::bg_char_tile_loc32(128));

   gba::lcd.set_options(gba::lcd_options{}
                           .set(gba::lcd_opt::forced_blank::off)
                           .set(gba::lcd_opt::display_bg0::on)
                           .set(gba::lcd_opt::display_bg1::on)
                           .set(gba::lcd_opt::bg_mode::mode_0)
                           .set(gba::lcd_opt::display_obj::on)
                           .set(gba::lcd_opt::obj_char_mapping::one_dimensional));

   {
      using namespace gba::bg_opt;
      gba::bg0.set_options(gba::bg_options{}.set(screen_size::text_256x256).set(screen_base_block::b60));
      gba::bg1.set_options(gba::bg_options{}.set(screen_size::text_256x256).set(screen_base_block::b62));
      const auto start = gba::bg_screen_loc16(screen_base_block::b62);
      for (unsigned y = 0; y < 32; ++y) {
         for (unsigned x = 0; x < 32; ++x) {
            const auto copy_from = test_map::map.low_priority_tiles + x + y * test_map::map.width;
            gba::dma3_copy(copy_from, copy_from + 32, start + x + y * 32);
         }
      }
   }

   const auto write_at = [](const char* c, int x, int y) {
      for (int i = 0; c[i] != '\0'; ++i) {
         gba::bg_screen_loc16(gba::bg_opt::screen_base_block::b60)[x + i + y * 32] = c[i];
      }
   };

   for (int i = 0; i < 128; ++i) {
      gba::obj{i}.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
   }

   gba::keypad_status keypad;

   const auto snake_obj = gba::obj{0};

   walker snake{
      16, 16, 0, 0, 0, 0, obj_animation_handler{snake_obj, 0, animations::walk_down_idle, obj_pal0::snake_walk}};
   snake_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable).set(gba::obj_opt::shape::vertical));
   snake_obj.set_attr1(gba::obj_attr1_options{}.set(gba::obj_opt::size::v8x16));
   walk_handler(snake, gba::obj{0});

   std::size_t frame_counter = 0;

   while (true) {
      while (gba::in_vblank()) {}
      while (!gba::in_vblank()) {}

      frame_counter += 1;
      keypad.update();

      if (keypad.up_held()) {
         snake.y_change = -1;
      }
      else if (keypad.down_held()) {
         snake.y_change = 1;
      }
      else {
         snake.y_change = 0;
      }

      if (keypad.left_held()) {
         snake.x_change = -1;
      }
      else if (keypad.right_held()) {
         snake.x_change = 1;
      }
      else {
         snake.x_change = 0;
      }

      // Just use 129 (solid green tile) as the only non-collision for now
      const auto tile_at
         = [&](int x, int y) { return test_map::map.low_priority_tiles[x / 8 + ((y + 8) / 8) * test_map::map.width]; };
      for (const auto& y_offset : {0, 7}) {
         if (
            tile_at(snake.x + snake.x_change, snake.y + y_offset) != 129
            || tile_at(snake.x + snake.x_change + 7, snake.y + y_offset) != 129) {
            snake.x -= snake.x_change;
         }
      }
      for (const auto& x_offset : {0, 7}) {
         if (
            tile_at(snake.x + x_offset, snake.y + snake.y_change) != 129
            || tile_at(snake.x + x_offset, snake.y + snake.y_change + 7) != 129) {
            snake.y -= snake.y_change;
         }
      }

      walk_handler(snake, gba::obj{0});

      write_at(std::format("{: >3}, {: >3}", snake.x, snake.y).c_str(), 0, 19);
   }
}
