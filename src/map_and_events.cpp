#include "map_and_events.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/font.hpp"
#include "generated/global_events.hpp"
#include "generated/message_box.hpp"
#include "generated/obj_pal0.hpp"
#include "generated/obj_pal1.hpp"
#include "generated/snake_walk.hpp"
#include "generated/test_tileset.hpp"
#include "generated/walk.hpp"

#include <algorithm>
#include <ranges>
#include <utility>

namespace map_engine {

namespace {

inline constexpr auto text_screen_base = gba::bg_opt::screen_base_block::b58;
inline constexpr auto low_priority_screen_base = gba::bg_opt::screen_base_block::b60;
inline constexpr auto high_priority_screen_base = gba::bg_opt::screen_base_block::b62;

inline constexpr auto text_bg = gba::bg0;
inline constexpr auto low_priority_bg = gba::bg1;
inline constexpr auto high_priority_bg = gba::bg2;

inline constexpr auto text_x = 1;
inline constexpr auto text_y = 16;

// This is used in place of a walker event for the main character
inline constexpr walker_event dummy_walker_event{
   0, 0, 0, 0, 0, false, obj_pal0::snake_walk, animations::walk_down_idle};

constexpr auto write_at_n = [](const char8_t* c, const int n, const int start_x, const int start_y) noexcept {
   auto x = start_x;
   auto y = start_y;
   for (int i = 0; i < n; ++i) {
      if (c[i] == u8'\n') {
         x = start_x;
         y += 1;
      }
      else {
         gba::bg_screen_loc16(text_screen_base)[x + y * 32] = static_cast<char>(c[i]);
         x += 1;
      }
   }
};

constexpr auto copy_screen = [](const std::uint16_t (&screen)[600], gba::bg_opt::screen_base_block loc) noexcept {
   for (int y = 0; y < screen_height / 8; ++y) {
      const auto start = std::begin(screen) + y * (screen_width / 8);
      const auto offset = screen_width / 8;
      const auto bg_offset = y * 32;
      gba::dma3_copy(start, start + offset, gba::bg_screen_loc16(loc) + bg_offset);
   }
};

constexpr auto clear_screen = [](gba::bg_opt::screen_base_block loc) noexcept {
   const auto start = gba::bg_screen_loc32(loc);
   const auto size = (256 / 8) * (256 / 8) / 2;
   gba::dma3_fill(start, start + size, 0);
};

void scroll_layer_tiles(
   camera cam,
   int delta_x,
   int delta_y,
   gba::bg_opt::screen_base_block loc,
   const std::uint16_t* tiles,
   int map_width) noexcept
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
         start[(tile_x % 32) + (tile_y % 32) * 32] = tiles[tile_x + tile_y * map_width];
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
         start[(tile_x % 32) + (tile_y % 32) * 32] = tiles[tile_x + tile_y * map_width];
      }
   }
}

void draw_layer_tiles(
   camera cam, gba::bg_opt::screen_base_block loc, const std::uint16_t* tiles, int map_width) noexcept
{
   // Pass arbitrarily high delta x/y so the entire layer is redrawn
   scroll_layer_tiles(cam, 1000, 1000, loc, tiles, map_width);
}

bool collision(const sized_obj& lhs, const sized_obj& rhs) noexcept
{
   return lhs.x + lhs.width > rhs.x && lhs.x < rhs.x + rhs.width && lhs.y + lhs.height > rhs.y
       && lhs.y < rhs.y + rhs.height;
}

} // end anonymous namespace

void walker::step(
   const gba::obj obj,
   const camera cam,
   const map_data& map,
   const static_vector<walker*, max_num_walkers>& walkers) noexcept
{
   const auto start_x_change = x_change;
   const auto start_y_change = y_change;
   if (x_change != 0 || y_change != 0) {
      // Check for tile collision
      const auto is_collision = [&](int x, int y) { return map.is_collision_tile(x / 8, (y + 8) / 8); };
      const auto fix_loc_from_change
         = [](int loc, int change) { return change > 0 ? (loc + change) / 8 * 8 : (loc + change + 7) / 8 * 8; };
      for (const auto& y_offset : {0, 7}) {
         if (is_collision(x + x_change, y + y_offset) || is_collision(x + x_change + 7, y + y_offset)) {
            x = fix_loc_from_change(x, x_change);
            x_change = 0;
         }
      }
      for (const auto& x_offset : {0, 7}) {
         if (is_collision(x + x_offset, y + y_change) || is_collision(x + x_offset, y + y_change + 7)) {
            y = fix_loc_from_change(y, y_change);
            y_change = 0;
         }
      }

      // Check for walker collision
      for (const auto& walk : walkers) {
         if (walk == this) {
            continue;
         }
         if (x_change != 0 && collision({x + x_change, y + 8, 8, 8}, {walk->x, walk->y + 8, 8, 8})) {
            x = x_change < 0 ? walk->x + 8 : walk->x - 8;
            x_change = 0;
         }
         if (y_change != 0 && collision({x, y + y_change + 8, 8, 8}, {walk->x, walk->y + 8, 8, 8})) {
            y = y_change < 0 ? walk->y + 8 : walk->y - 8;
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

void init() noexcept
{
   // Copy palettes in
   gba::dma3_copy(std::begin(obj_pal0::palette), std::end(obj_pal0::palette), gba::obj_palette_addr32(0));
   gba::dma3_copy(std::begin(obj_pal1::palette), std::end(obj_pal1::palette), gba::obj_palette_addr32(1));
   gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::bg_palette_addr32(0));
   // Copy map tiles in
   gba::dma3_copy(std::begin(bg_pal0::font), std::end(bg_pal0::font), gba::bg_char_tile_loc32(0));
   gba::dma3_copy(std::begin(bg_pal0::test_tileset), std::end(bg_pal0::test_tileset), gba::bg_char_tile_loc32(128));
   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(gba::lcd_options{}
                              .set(forced_blank::off)
                              .set(display_bg0::on)
                              .set(display_bg1::on)
                              .set(display_bg2::on)
                              .set(bg_mode::mode_0)
                              .set(display_obj::on)
                              .set(obj_char_mapping::one_dimensional));
   }
   {
      using namespace gba::bg_opt;
      text_bg.set_options(gba::bg_options{}.set(screen_size::text_256x256).set(text_screen_base).set(priority::p0));
      low_priority_bg.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(low_priority_screen_base).set(priority::p2));
      high_priority_bg.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(high_priority_screen_base).set(priority::p1));
   }
   // Disable all sprites
   for (int i = 0; i < 128; ++i) {
      using namespace gba::obj_opt;
      gba::obj{i}.set_attr0(gba::obj_attr0_options{}.set(display::disable).set(rot_scale::disable));
   }
   // Make sure scroll locations haven't been messed with
   low_priority_bg.set_scroll(0, 0);
   high_priority_bg.set_scroll(0, 0);
   text_bg.set_scroll(0, 0);
}

void run_map(
   int player_x, int player_y, const map_data& map, int event_layer_no, obj_animation_frame* player_anim) noexcept
{

   walker player{
      player_x,
      player_y,
      &dummy_walker_event,
      obj_animation_handler{
         gba::obj{0}, 0, player_anim ? player_anim : animations::walk_down_idle, obj_pal0::snake_walk}};
   static_vector<walker, max_num_walkers - 1> event_walkers;
   for (const auto& [i, event] : std::views::enumerate(map.event_layers[event_layer_no].walker_events)) {
      event_walkers.push_back(walker{
         event.x,
         event.y,
         &event,
         obj_animation_handler{
            gba::obj{1 + i}, static_cast<std::uint16_t>(2 + 2 * i), event.default_anim, event.graphics}});
   }
   static_vector<walker*, max_num_walkers> walker_pointers;
   walker_pointers.push_back(&player);
   for (auto& walk : event_walkers) {
      walker_pointers.push_back(&walk);
   }

   const auto sort_walkers_by_y
      = [&]() { std::ranges::sort(walker_pointers, std::greater<>{}, [](const auto& w) { return w->y; }); };
   sort_walkers_by_y();
   for (const auto& [i, walk] : std::views::enumerate(walker_pointers)) {
      const auto obj = gba::obj{i};
      obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable).set(gba::obj_opt::shape::vertical));
      obj.set_attr1(gba::obj_attr1_options{}.set(gba::obj_opt::size::v8x16));
      obj.set_attr2(gba::obj_attr2_options{}.set(gba::obj_opt::priority::p2));
   }

   camera cam;
   const auto center_camera_on = [&](const walker& walk) {
      cam.x = walk.x + 4 - screen_width / 2;
      cam.y = walk.y + 8 - screen_height / 2;
   };

   // Update all the events to start so they appear properly
   center_camera_on(player);
   for (auto&& [i, walk] : std::views::enumerate(walker_pointers)) {
      walk->step(gba::obj{i}, cam, map, walker_pointers);
   }
   // Draw both layers and scroll them
   draw_layer_tiles(cam, low_priority_screen_base, map.low_priority_tiles, map.width);
   draw_layer_tiles(cam, high_priority_screen_base, map.high_priority_tiles, map.width);
   low_priority_bg.set_scroll(cam.x, cam.y);
   high_priority_bg.set_scroll(cam.x, cam.y);

   gba::keypad_status keypad;
   while (true) {
      while (gba::in_vblank()) {}
      while (!gba::in_vblank()) {}

      keypad.update();

      // Movement of player character
      const int change_amount = keypad.b_held() ? 1 : 3;
      if (keypad.up_held()) {
         player.y_change = -change_amount;
      }
      else if (keypad.down_held()) {
         player.y_change = change_amount;
      }
      else {
         player.y_change = 0;
      }

      if (keypad.left_held()) {
         player.x_change = -change_amount;
      }
      else if (keypad.right_held()) {
         player.x_change = change_amount;
      }
      else {
         player.x_change = 0;
      }

      if (keypad.a_pressed()) {
         // Handle walker interactions
         // Animation and x, y offset
         static constexpr std::tuple<const obj_animation_frame*, int, int> anim_to_offsets[]{
            {animations::walk_down, 0, 8},
            {animations::walk_down_idle, 0, 8},
            {animations::walk_up, 0, -8},
            {animations::walk_up_idle, 0, -8},
            {animations::walk_right, 8, 0},
            {animations::walk_right_idle, 8, 0},
            {animations::walk_left, -8, 0},
            {animations::walk_left_idle, -8, 0},
         };

         const auto offset = std::ranges::find_if(
            anim_to_offsets, [&](const auto& x) { return std::get<0>(x) == player.handler.current_animation(); });
         const auto& [dummy, x_off, y_off] = *offset;
         (void)dummy;

         const auto collide_box = sized_obj{player.x + x_off, player.y + y_off + 8, 8, 8};
         for (auto&& [i, walk] : std::views::enumerate(walker_pointers)) {
            if (walk == &player) {
               continue;
            }

            if (collision(collide_box, {walk->x, walk->y + 8, 8, 8})) {
               static constexpr std::pair<const obj_animation_frame*, const obj_animation_frame*> anim_to_opposite[]{
                  {animations::walk_down, animations::walk_up_idle},
                  {animations::walk_down_idle, animations::walk_up_idle},
                  {animations::walk_up, animations::walk_down_idle},
                  {animations::walk_up_idle, animations::walk_down_idle},
                  {animations::walk_right, animations::walk_left_idle},
                  {animations::walk_right_idle, animations::walk_left_idle},
                  {animations::walk_left, animations::walk_right_idle},
                  {animations::walk_left_idle, animations::walk_right_idle},
               };

               const auto& [dummy, to_anim]
                  = *(std::begin(anim_to_opposite) + std::distance(std::begin(anim_to_offsets), offset));
               (void)dummy;

               walk->handler.change_animation(gba::obj{i * 2}, to_anim);
               // process walkers so animations update
               sort_walkers_by_y();
               for (auto&& [i, walk] : std::views::enumerate(walker_pointers)) {
                  walk->step(gba::obj{i}, cam, map, walker_pointers);
               }
               const auto event_no = walk->base->event_index;
               const auto cur_event = events::data[event_no];
               for (int i = 0; i < std::ssize(cur_event); ++i) {
                  switch (cur_event[i]) {
                  case events::display_text: {
                     copy_screen(screens::message_box, text_screen_base);
                     const auto num_chars = static_cast<int>(cur_event[i + 1]);
                     write_at_n(&cur_event[i + 2], num_chars, text_x, text_y);
                     i += num_chars + 1;
                     keypad.update();
                     while (!keypad.a_pressed()) {
                        keypad.update();
                     }
                     clear_screen(text_screen_base);
                  }
                  }
               }
               break;
            }
         }

         // TODO: Trigger events and treasure chests
      }

      // Handle walkers
      sort_walkers_by_y();
      for (auto&& [i, walk] : std::views::enumerate(walker_pointers)) {
         walk->step(gba::obj{i}, cam, map, walker_pointers);
      }

      // Move camera and scroll
      const auto start_x = cam.x;
      const auto start_y = cam.y;
      center_camera_on(player);
      scroll_layer_tiles(
         cam, cam.x - start_x, cam.y - start_y, low_priority_screen_base, map.low_priority_tiles, map.width);
      scroll_layer_tiles(
         cam, cam.x - start_x, cam.y - start_y, high_priority_screen_base, map.high_priority_tiles, map.width);
      low_priority_bg.set_scroll(start_x, start_y);
      high_priority_bg.set_scroll(start_x, start_y);
   }
}

} // end namespace map_engine
