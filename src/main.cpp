#include "gba.hpp"

#include "animation.hpp"
#include "common_classes.hpp"
#include "static_vector.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/font.hpp"
#include "generated/obj_pal0.hpp"
#include "generated/obj_pal1.hpp"
#include "generated/snake_walk.hpp"
#include "generated/test_map.hpp"
#include "generated/test_tileset.hpp"
#include "generated/walk.hpp"

#include <algorithm>
#include <format>
#include <random>
#include <ranges>
#include <utility>

inline constexpr auto screen_width = 240;
inline constexpr auto screen_height = 160;

struct camera {
   int x;
   int y;
};

struct sized_obj {
   int x;
   int y;
   int width;
   int height;
};

bool collision(const sized_obj& lhs, const sized_obj& rhs) noexcept
{
   return lhs.x + lhs.width > rhs.x && lhs.x < rhs.x + rhs.width && lhs.y + lhs.height > rhs.y
       && lhs.y < rhs.y + rhs.height;
}

struct walker {
   int x;
   int y;
   int x_change;
   int y_change;
   int prev_x_change;
   int prev_y_change;
   const walker_event* base;
   obj_animation_handler handler;

   void step(
      const gba::obj obj, const camera cam, const map_data& map, const static_vector<walker*, 32>& walkers) noexcept
   {
      const auto start_x_change = x_change;
      const auto start_y_change = y_change;
      const auto fix_change
         = [](int loc, int change) { return change > 0 ? (loc + change) / 8 * 8 : (loc + change + 7) / 8 * 8; };
      if (x_change != 0 || y_change != 0) {
         // Check for tile collision
         const auto is_collision = [&](int x, int y) { return map.is_collision_tile(x / 8, (y + 8) / 8); };
         for (const auto& y_offset : {0, 7}) {
            if (is_collision(x + x_change, y + y_offset) || is_collision(x + x_change + 7, y + y_offset)) {
               x = fix_change(x, x_change);
               x_change = 0;
            }
         }
         for (const auto& x_offset : {0, 7}) {
            if (is_collision(x + x_offset, y + y_change) || is_collision(x + x_offset, y + y_change + 7)) {
               y = fix_change(y, y_change);
               y_change = 0;
            }
         }

         // Check for walker collision
         for (const auto& walk : walkers) {
            if (walk == this) {
               continue;
            }
            if (collision({x + x_change, y + 8, 8, 8}, {walk->x, walk->y + 8, 8, 8})) {
               x = fix_change(x, x_change);
               x_change = 0;
            }
            if (collision({x, y + y_change + 8, 8, 8}, {walk->x, walk->y + 8, 8, 8})) {
               y = fix_change(y, y_change);
               y_change = 0;
            }
         }
      }

      if (x_change == 0 && y_change == 0) {
         constexpr std::array<std::pair<const obj_animation_frame*, const obj_animation_frame*>, 4> idle_mapping{
            {{animations::walk_left, animations::walk_left_idle},
             {animations::walk_right, animations::walk_right_idle},
             {animations::walk_down, animations::walk_down_idle},
             {animations::walk_up, animations::walk_up_idle}}};
         for (const auto& [from, to] : idle_mapping) {
            if (handler.current_animation() == from) {
               handler.change_animation(obj, to);
            }
         }
      }

      if (start_y_change < 0) {
         if (prev_x_change == 0 || prev_y_change > 0) {
            handler.change_animation(obj, animations::walk_up);
         }
      }
      else if (start_y_change > 0) {
         if (prev_x_change == 0 || prev_y_change < 0) {
            handler.change_animation(obj, animations::walk_down);
         }
      }
      if (start_x_change < 0) {
         if (prev_y_change == 0 || prev_x_change > 0) {
            handler.change_animation(obj, animations::walk_left);
         }
      }
      else if (start_x_change > 0) {
         if (prev_y_change == 0 || prev_x_change < 0) {
            handler.change_animation(obj, animations::walk_right);
         }
      }

      x += x_change;
      y += y_change;
      prev_x_change = x_change;
      prev_y_change = y_change;

      const auto adj_x = x - cam.x;
      const auto adj_y = y - cam.y;
      if (adj_x + 8 >= 0 && adj_y + 16 >= 0 && adj_x < screen_width && adj_y < screen_height) {
         obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable));
         obj.set_attr2(gba::obj_attr2_options{}.set(gba::obj_opt::palette_num{base->palette_no}));
         obj.set_loc(adj_x, adj_y);
      }
      else {
         obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
      }
      handler.step_animation(obj);
   }
};

void scroll_layer(
   camera cam, int delta_x, int delta_y, gba::bg_opt::screen_base_block loc, const std::uint16_t* tiles) noexcept
{
   const auto start = gba::bg_screen_loc16(loc);
   // This only works properly if cam.x >= 0 and cam.y >= 0
   // This is OK because a negative camera offset would be outside of the map anyways
   const auto offset_x = cam.x / 8;
   const auto offset_y = cam.y / 8;
   // The below would support negative offsets
   // const auto offset_x = cam.x < 0 ? (cam.x - 7) / 8 : cam.x / 8;
   // const auto offset_y = cam.x < 0 ? (cam.y - 7) / 8 : cam.y / 8;
   // Scroll x
   const auto x_scroll_amount = delta_x < 0 ? std::min(std::abs(delta_x - 7) / 8, 31) : std::min((delta_x + 7) / 8, 31);
   const auto start_x = delta_x < 0 ? 0 : 31 - x_scroll_amount;
   const auto end_x = delta_x < 0 ? x_scroll_amount : 31;
   for (int x = start_x; x != end_x; ++x) {
      const unsigned tile_x = x + offset_x;
      for (int y = 0; y != 21; ++y) {
         const unsigned tile_y = y + offset_y;
         start[(tile_x % 32) + (tile_y % 32) * 32] = tiles[tile_x + tile_y * test_map::map.width];
      }
   }
   // Scroll y
   const auto y_scroll_amount = delta_y < 0 ? std::min(std::abs(delta_y - 7) / 8, 21) : std::min((delta_y + 7) / 8, 21);
   const auto start_y = delta_y < 0 ? 0 : 21 - y_scroll_amount;
   const auto end_y = delta_y < 0 ? y_scroll_amount : 21;
   for (int y = start_y; y != end_y; ++y) {
      const unsigned tile_y = y + offset_y;
      for (int x = 0; x != 31; ++x) {
         const unsigned tile_x = x + offset_x;
         start[(tile_x % 32) + (tile_y % 32) * 32] = tiles[tile_x + tile_y * test_map::map.width];
      }
   }
}

// This is used in place of a walker event for the main character
inline constexpr walker_event dummy_walker_event{0, 0, 0, 0, false, obj_pal0::snake_walk, animations::walk_down_idle};

inline constexpr walker_event test_event{168, 112, 0, 1, true, obj_pal0::snake_walk, animations::walk_down_idle};

int main()
{
   constexpr auto screen_width = 240;
   constexpr auto screen_height = 160;
   gba::set_fast_mode();

   // Copy palettes in
   gba::dma3_copy(std::begin(obj_pal0::palette), std::end(obj_pal0::palette), gba::obj_palette_addr32(0));
   gba::dma3_copy(std::begin(obj_pal1::palette), std::end(obj_pal1::palette), gba::obj_palette_addr32(1));
   gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::bg_palette_addr32(0));
   // Copy map tiles in
   gba::dma3_copy(std::begin(bg_pal0::font), std::end(bg_pal0::font), gba::bg_char_tile_loc32(0));
   gba::dma3_copy(std::begin(bg_pal0::test_tileset), std::end(bg_pal0::test_tileset), gba::bg_char_tile_loc32(128));

   gba::lcd.set_options(gba::lcd_options{}
                           .set(gba::lcd_opt::forced_blank::off)
                           .set(gba::lcd_opt::display_bg0::on)
                           .set(gba::lcd_opt::display_bg1::on)
                           .set(gba::lcd_opt::display_bg2::on)
                           .set(gba::lcd_opt::bg_mode::mode_0)
                           .set(gba::lcd_opt::display_obj::on)
                           .set(gba::lcd_opt::obj_char_mapping::one_dimensional));

   {
      using namespace gba::bg_opt;
      gba::bg0.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(screen_base_block::b60).set(priority::p0));
      gba::bg1.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(screen_base_block::b62).set(priority::p1));
      gba::bg2.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(screen_base_block::b58).set(priority::p0));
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
   const auto event_obj = gba::obj{1};

   walker snake{
      120,
      72,
      0,
      0,
      0,
      0,
      &dummy_walker_event,
      obj_animation_handler{snake_obj, 0, animations::walk_down_idle, obj_pal0::snake_walk}};
   walker test_walker{
      test_event.x,
      test_event.y,
      0,
      0,
      0,
      0,
      &test_event,
      obj_animation_handler{event_obj, 2, test_event.default_anim, test_event.graphics}};
   static_vector<walker*, 32> walkers;
   walkers.push_back(&snake);
   walkers.push_back(&test_walker);
   for (const auto& obj : {snake_obj, event_obj}) {
      obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable).set(gba::obj_opt::shape::vertical));
      obj.set_attr1(gba::obj_attr1_options{}.set(gba::obj_opt::size::v8x16));
      obj.set_attr2(gba::obj_attr2_options{}.set(gba::obj_opt::priority::p1));
   }
   event_obj.set_attr2(gba::obj_attr2_options{}.set(gba::obj_opt::palette_num::p1));

   std::size_t frame_counter = 0;

   camera cam;
   // Draw the layers
   scroll_layer(cam, 1000, 1000, gba::bg_opt::screen_base_block::b62, test_map::map.low_priority_tiles);
   scroll_layer(cam, 1000, 1000, gba::bg_opt::screen_base_block::b58, test_map::map.high_priority_tiles);
   while (true) {
      while (gba::in_vblank()) {}
      while (!gba::in_vblank()) {}

      const auto start = gba::current_scanline();

      frame_counter += 1;
      keypad.update();

      const int change_amount = keypad.b_held() ? 1 : 3;

      if (keypad.up_held()) {
         snake.y_change = -change_amount;
      }
      else if (keypad.down_held()) {
         snake.y_change = change_amount;
      }
      else {
         snake.y_change = 0;
      }

      if (keypad.left_held()) {
         snake.x_change = -change_amount;
      }
      else if (keypad.right_held()) {
         snake.x_change = change_amount;
      }
      else {
         snake.x_change = 0;
      }

      std::ranges::sort(walkers, std::greater<>{}, [](const auto& w) { return w->y; });

      for (auto&& [i, walk] : std::views::enumerate(walkers)) {
         walk->step(gba::obj{i}, cam, test_map::map, walkers);
      }

      const auto start_x = cam.x;
      const auto start_y = cam.y;

      cam.x = snake.x + 4 - screen_width / 2;
      cam.y = snake.y + 8 - screen_height / 2;
      gba::bg1.set_scroll(cam.x, cam.y);
      gba::bg2.set_scroll(cam.x, cam.y);
      scroll_layer(
         cam, cam.x - start_x, cam.y - start_y, gba::bg_opt::screen_base_block::b62, test_map::map.low_priority_tiles);
      scroll_layer(
         cam, cam.x - start_x, cam.y - start_y, gba::bg_opt::screen_base_block::b58, test_map::map.high_priority_tiles);

      const auto num_scanlines = gba::current_scanline() - start;

      write_at(std::format("{: >3}", num_scanlines).c_str(), 0, 18);
      write_at(std::format("{: >4}, {: >4}", snake.x, snake.y).c_str(), 0, 19);
   }
}
