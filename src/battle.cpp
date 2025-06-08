#include "battle.hpp"

#include "generated/battles.hpp"
#include "generated/bg_pal0.hpp"
#include "generated/font.hpp"
#include "generated/obj_pal0.hpp"
#include "generated/obj_pal1.hpp"
#include "generated/obj_pal2.hpp"
#include "generated/obj_pal3.hpp"
#include "generated/snake_walk.hpp"
#include "generated/walk.hpp"

#include "animation.hpp"
#include "common.hpp"
#include "common_classes.hpp"
#include "constants.hpp"
#include "display_stats.hpp"
#include "enemy_ai.hpp"
#include "gba.hpp"
#include "globals.hpp"

#include <iterator>
#include <limits>
#include <numeric>
#include <ranges>
#include <variant>

namespace {

constexpr std::array<std::int8_t, 4> default_target_cursor_memory{{-1, -1, -1, -1}};

// Some unfortunate globals, but they were moved from save data so it'd be difficult to
// rework them to be not global
constinit std::array<std::int8_t, 4> attack_memory_cursor = default_target_cursor_memory;
constinit std::array<std::array<std::int8_t, max_skills_per_char>, 4> skill_target_cursor_memory;
constinit std::array<std::array<std::int8_t, max_skills_per_char>, 4> magic_target_cursor_memory;
constinit std::array<std::array<std::int8_t, number_of_items>, 4> item_target_cursor_memory;

constexpr auto base_y = 32;
constexpr auto player_x = 180;
constexpr std::pair<std::int16_t, std::int16_t> enemy_locs[]{
   {128, base_y},
   {128, base_y + 44},
   {88, base_y},
   {88, base_y + 44},
   {48, base_y},
   {48, base_y + 44},
   {8, base_y},
   {8, base_y + 44},
};
constexpr std::pair<std::int16_t, std::int16_t> player_locs[]{
   {player_x, base_y}, {player_x, base_y + 20}, {player_x, base_y + 40}, {player_x, base_y + 60}};

constexpr auto show_no_damage = std::numeric_limits<int>::lowest();
constexpr auto show_miss = std::numeric_limits<int>::lowest() + 1;

constexpr auto start_free_sprite_tile = 16 * 8 + std::ssize(player_locs) * 2;
constexpr auto start_free_obj = 0;
constexpr auto tile_arrow = start_free_sprite_tile;
constexpr auto tile_hollow_arrow = tile_arrow + 1;
constexpr auto tile_start_damage_nums = start_free_sprite_tile + 2;
constexpr auto tile_start_healing_nums = tile_start_damage_nums + 10;
constexpr auto tile_start_miss = tile_start_healing_nums + 10;
constexpr auto start_battle_anim_tile = tile_start_miss + 3;

constexpr auto background_screen_base = gba::bg_opt::screen_base_block::b58;
constexpr auto text_screen_base = gba::bg_opt::screen_base_block::b60;
constexpr auto turn_screen_base = gba::bg_opt::screen_base_block::b62;
constexpr auto stats_screen_base = gba::bg_opt::screen_base_block::b56;
constexpr auto background_bg = gba::bg0;
constexpr auto text_bg = gba::bg1;
constexpr auto turn_bg = gba::bg2;
constexpr auto stats_bg = gba::bg3;
constexpr auto start_enemy_arrow_obj = 0;
constexpr auto start_player_arrow_obj = 8;

should_reset wait_for_a_press(gba::keypad_status& keypad)
{
   while (true) {
      keypad.update();
      if (keypad.a_pressed() || keypad.r_held()) {
         return should_reset::no;
      }
      if (keypad.soft_reset_buttons_held()) {
         return should_reset::yes;
      }
   }
};

int calc_enemy_offset(int x, int y) noexcept { return 6 - x * 2 + y; }

void display_top_text_in_box(std::span<const char8_t> to_display) noexcept
{
   draw_text_box(text_screen_base, 0, 0, screen_tile_width, 3);
   const auto x_loc = screen_tile_width / 2 - to_display.size() / 2;
   write_at(text_screen_base, to_display, x_loc, 1);
}

void clear_top_textbox() noexcept
{
   const auto start_span = gba::bg_screen_loc16(text_screen_base);
   const std::span<volatile std::uint16_t, 256 / 8 * 3> to_clear{start_span, 256 / 8 * 3};
   std::ranges::fill(to_clear, 0);
}

should_reset display_insufficient_mp(gba::keypad_status& keypad) noexcept
{
   display_top_text_in_box(u8"Insufficient MP");
   if (wait_for_a_press(keypad) == should_reset::yes) {
      return should_reset::yes;
   }
   clear_top_textbox();
   return should_reset::no;
}

struct soft_reset {};
struct b_pressed {};
struct no_valid_targets {};

using single_target_result = std::variant<soft_reset, b_pressed, single_target_choice, no_valid_targets>;
using party_target_result = std::variant<soft_reset, b_pressed, party_target_choice, no_valid_targets>;
using turn_result = std::variant<soft_reset, user_skill_and_target>;

void display_player_name_in_top_textbox(int player_index) noexcept
{
   std::size_t len = current_data.player_names[player_index].size();
   for (std::size_t i = 0; i < current_data.player_names[player_index].size(); ++i) {
      if (current_data.player_names[player_index][i] == u8'\0') {
         len = i;
         break;
      }
   }
   display_top_text_in_box({current_data.player_names[player_index].data(), len});
}

single_target_result select_single_target(
   gba::keypad_status& keypad,
   const std::array<combatant, std::ssize(enemy_locs)>& enemies,
   const std::array<std::uint16_t, std::ssize(enemy_locs)>& enemy_indexes,
   default_target target,
   dead_targetting dead_target_option,
   std::int8_t default_index) noexcept
{
   const auto find_first_valid_enemy = [&]() noexcept -> std::pair<int, int> {
      for (int x = 3; x >= 0; --x) {
         for (int y = 0; y < 2; ++y) {
            if (can_target(enemies[calc_enemy_offset(x, y)], dead_target_option)) {
               return {x, y};
            }
         }
      }
      return {-1, 0};
   };
   const auto find_first_valid_player = [&]() noexcept -> std::pair<int, int> {
      for (int y = 0; y < 4; ++y) {
         if (can_target(current_data.player_stats[y], dead_target_option)) {
            return {0, y};
         }
      }
      return {-1, 0};
   };

   auto [targetting_enemies, x, y] = [&]() noexcept {
      const bool targetting_enemies = target == default_target::enemy;
      if (default_index == -1) {
         const auto [x, y] = targetting_enemies ? find_first_valid_enemy() : find_first_valid_player();
         return std::make_tuple(targetting_enemies, x, y);
      }
      else {
         static constexpr std::pair<std::int8_t, std::int8_t> index_to_enemy_x_y[]{
            {3, 0}, {3, 1}, {2, 0}, {2, 1}, {1, 0}, {1, 1}, {0, 0}, {0, 1}};
         const int x = targetting_enemies ? index_to_enemy_x_y[default_index].first : 0;
         const int y
            = targetting_enemies ? index_to_enemy_x_y[default_index].second : default_index - std::ssize(enemies);
         const auto& combatant_target = targetting_enemies
                                         ? enemies[default_index]
                                         : current_data.player_stats[default_index - std::ssize(enemies)];
         if (can_target(combatant_target, dead_target_option)) {
            return std::tuple(targetting_enemies, x, y);
         }
         const auto [final_x, final_y] = targetting_enemies ? find_first_valid_enemy() : find_first_valid_player();
         return std::make_tuple(target == default_target::enemy, final_x, final_y);
      }
   }();

   if (x == -1) {
      // try to find a valid target on the other side
      targetting_enemies = !targetting_enemies;
      std::tie(x, y) = targetting_enemies ? find_first_valid_enemy() : find_first_valid_player();
      if (x == -1) {
         return no_valid_targets{};
      }
   }

   const auto calc_arrow_num = [&]() {
      return targetting_enemies ? start_enemy_arrow_obj + calc_enemy_offset(x, y) : start_player_arrow_obj + y;
   };

   while (true) {
      wait_one_frame();

      keypad.update();

      // disable old arrow
      const gba::obj old_arrow_obj{calc_arrow_num()};
      old_arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));

      if (keypad.soft_reset_buttons_held()) {
         return soft_reset{};
      }
      else if (keypad.b_pressed()) {
         return b_pressed{};
      }
      else if (keypad.a_pressed()) {
         return single_target_choice{
            targetting_enemies ? calc_enemy_offset(x, y) : static_cast<int>(std::ssize(enemy_locs) + y)};
      }
      else if (keypad.select_pressed()) {
         const auto& [show_stats_for, name] = [&]() -> std::pair<const combatant&, std::span<const char8_t>> {
            if (targetting_enemies) {
               const auto& name = enemy_information[enemy_indexes[calc_enemy_offset(x, y)]].name;
               return {enemies[calc_enemy_offset(x, y)], std::span{name, static_cast<std::size_t>(u8strlen(name))}};
            }
            const auto name = current_data.player_names[y].data();
            return {current_data.player_stats[y], {name, static_cast<std::size_t>(u8strlen(name))}};
         }();
         const auto res =
            show_stat_screen(
               keypad,
               stats_screen_base,
               show_stats_for,
               name
            );
         if (res == should_reset::yes) {
            return soft_reset{};
         }
      }

      int x_change = 0;
      int y_change = 0;
      // only allow one of left/right and up/down to simplify things
      if (keypad.left_pressed()) {
         x_change = -1;
      }
      else if (keypad.right_pressed()) {
         x_change = 1;
      }
      else if (keypad.up_pressed()) {
         y_change = -1;
      }
      else if (keypad.down_pressed()) {
         y_change = 1;
      }

      if (targetting_enemies) {
         // This is to support up/down wrapping
         const int target_y = (y + y_change) & 1;
         // If up or down was pressed we always want to move rows if applicable
         if (target_y != y) {
            // We want 1, 3, 5, 7 if on the second row; otherwise 0, 2, 4, 6
            auto enemy_row
               = enemies | std::views::drop(static_cast<int>(target_y == 1)) | std::views::stride(2)
               | std::views::filter([&](const combatant& c) noexcept { return can_target(c, dead_target_option); });
            if (!enemy_row.empty()) {
               // start scanning
               static constexpr int x_offsets[]{0, -1, 1, -2, 2, -3, 3};
               for (const auto& x_off : x_offsets) {
                  const auto test_x = std::clamp(x + x_off, 0, 3);
                  if (can_target(enemies[calc_enemy_offset(test_x, target_y)], dead_target_option)) {
                     x = test_x;
                     break;
                  }
               }
               y = target_y;
            }
         }
         else if (x_change != 0) {
            bool changed = false;
            for (int test_x = x + x_change; test_x >= 0 && test_x < 4; test_x += x_change) {
               for (const auto& test_y : {y, y == 0 ? 1 : 0}) {
                  if (can_target(enemies[calc_enemy_offset(test_x, test_y)], dead_target_option)) {
                     x = test_x;
                     y = test_y;
                     changed = true;
                     break;
                  }
               }
               if (changed) {
                  break;
               }
            }
            // Switch to targetting allies instead of enemies when right is pushed and there was no change
            if (!changed && x_change == 1) {
               targetting_enemies = false;
               const auto [new_x, new_y] = find_first_valid_player();
               if (new_x != -1) {
                  x = new_x;
                  y = new_y;
               }
            }
         }
      }
      else {
         if (y_change != 0) {
            // This allows looping around with up/down from the top/bottom
            const auto start_y = (y + y_change) & 0b11;
            for (int test_y = start_y; test_y >= 0 && test_y <= 3; test_y += y_change) {
               if (can_target(current_data.player_stats[test_y], dead_target_option)) {
                  y = test_y;
                  break;
               }
            }
         }
         else if (x_change == -1) {
            targetting_enemies = true;
            const auto [new_x, new_y] = find_first_valid_enemy();
            if (new_x != -1) {
               x = new_x;
               y = new_y;
            }
         }
      }

      // enable arrow of new target
      const gba::obj arrow_obj{calc_arrow_num()};
      arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable));
      // also display the name in the top bar
      if (targetting_enemies) {
         const auto name = enemy_information[enemy_indexes[calc_enemy_offset(x, y)]].name;
         const auto len = static_cast<std::size_t>(u8strlen(name));
         std::array<char8_t, screen_tile_width - 2> buffer{{'M', '1', ':', ' '}};
         // This sets the number in the buffer to the correct value
         buffer[1] += calc_enemy_offset(x, y);
         for (std::size_t i = 0; i < len; ++i) {
            buffer[4 + i] = name[i];
         }
         display_top_text_in_box({buffer.data(), len + 4});
      }
      else {
         display_player_name_in_top_textbox(y);
      }
   }
}

party_target_result select_party_target(
   gba::keypad_status& keypad,
   const std::array<combatant, std::ssize(enemy_locs)>& enemies,
   default_target target,
   dead_targetting dead_target_option) noexcept
{
   const auto get_valid_players = [&]() noexcept {
      return current_data.player_stats
           | std::views::filter([&](const combatant& c) noexcept { return can_target(c, dead_target_option); });
   };
   const auto get_valid_enemies = [&]() noexcept {
      return enemies
           | std::views::filter([&](const combatant& c) noexcept { return can_target(c, dead_target_option); });
   };
   bool targetting_enemies
      = target == default_target::enemy ? !get_valid_enemies().empty() : get_valid_players().empty();

   // Check if any valid target exists
   if (get_valid_players().empty() && get_valid_enemies().empty()) {
      return no_valid_targets{};
   }

   while (true) {
      wait_one_frame();
      keypad.update();

      // clear old arrows
      for (int i = 0; i < 12; ++i) {
         const gba::obj arrow_obj{start_enemy_arrow_obj + i};
         arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
      }

      if (keypad.soft_reset_buttons_held()) {
         return soft_reset{};
      }
      else if (keypad.b_pressed()) {
         return b_pressed{};
      }
      else if (keypad.a_pressed()) {
         return party_target_choice{targetting_enemies};
      }

      // change targets if appropriate
      if (targetting_enemies && keypad.right_pressed()) {
         if (!get_valid_players().empty()) {
            targetting_enemies = false;
         }
      }
      else if (!targetting_enemies && keypad.left_pressed()) {
         if (!get_valid_enemies().empty()) {
            targetting_enemies = true;
         }
      }

      // draw arrows as appropriate
      if (targetting_enemies) {
         display_top_text_in_box(u8"All applicable enemies");
         for (const auto& [i, enemy] : std::views::enumerate(enemies)) {
            if (can_target(enemy, dead_target_option)) {
               const gba::obj arrow_obj{start_enemy_arrow_obj + i};
               arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable));
            }
         }
      }
      else {
         display_top_text_in_box(u8"All applicable party members");
         for (const auto& [i, player] : std::views::enumerate(current_data.player_stats)) {
            if (can_target(player, dead_target_option)) {
               const gba::obj arrow_obj{start_player_arrow_obj + i};
               arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable));
            }
         }
      }
   }
}

should_reset show_damage_numbers(const std::array<int, 12>& damage_dealt, int start_damage_obj) noexcept
{
   const auto show_damage_at = [&](int base_x, int base_y, int damage, int base_obj_no) noexcept {
      if (damage != show_miss) {
         const bool is_healing = damage < 0;
         const auto base_tile = is_healing ? tile_start_healing_nums : tile_start_damage_nums;
         damage = std::abs(damage);
         const int num_digits = [&]() {
            if (damage < 10) {
               return 1;
            }
            else if (damage < 100) {
               return 2;
            }
            else if (damage < 1000) {
               return 3;
            }
            else if (damage < 10000) {
               return 4;
            }
            else {
               return 5;
            }
         }();

         static constexpr std::array<int, 5> x_offset_list{{-16, -12, -9, -5, 0}};

         for (int i = 0; i < num_digits; ++i) {
            const auto display_digit = damage % 10;
            using namespace gba::obj_opt;
            const gba::obj damage_obj{base_obj_no + i};
            damage_obj.set_loc(base_x + x_offset_list[num_digits] + 7 * 5 - 7 * i, base_y);
            damage_obj.set_tile(base_tile + display_digit);
            damage_obj.set_attr0(gba::obj_attr0_options{}.set(shape::square).set(display::enable));
            damage_obj.set_attr1(gba::obj_attr1_options{}.set(size::s8x8).set(vflip::disable).set(hflip::disable));
            damage_obj.set_attr2(gba::obj_attr2_options{}.set(palette_num::p12).set(priority::p0));
            damage /= 10;
         }
      }
      else {
         for (int i = 0; i < 3; ++i) {
            using namespace gba::obj_opt;
            const gba::obj damage_obj{base_obj_no + i};
            damage_obj.set_loc(base_x + 7 * i + 7 * 2, base_y);
            damage_obj.set_tile(tile_start_miss + i);
            damage_obj.set_attr0(gba::obj_attr0_options{}.set(shape::square).set(display::enable));
            damage_obj.set_attr1(gba::obj_attr1_options{}.set(size::s8x8).set(vflip::disable).set(hflip::disable));
            damage_obj.set_attr2(gba::obj_attr2_options{}.set(palette_num::p12).set(priority::p0));
         }
      }
   };
   gba::keypad_status keypad;
   // Bounce the numbers
   for (int i = 0; i < 16; ++i) {
      static constexpr std::array<std::int8_t, 16> bounce_y{
         {0, -1, -2, -3, -4, -5, -6, -7, -7, -6, -5, -4, -3, -2, -1, 0}};
      keypad.update();
      if (keypad.soft_reset_buttons_held()) {
         return should_reset::yes;
      }

      for (const auto&& [enemy_no, offset] : std::views::enumerate(enemy_locs)) {
         if (damage_dealt[enemy_no] != show_no_damage) {
            show_damage_at(
               offset.first - 12,
               offset.second + 32 - 8 + bounce_y[i],
               damage_dealt[enemy_no],
               start_damage_obj + enemy_no * 5);
         }
      }

      for (const auto&& [player_no, offset] : std::views::enumerate(player_locs)) {
         if (damage_dealt[std::ssize(enemy_locs) + player_no] != show_no_damage) {
            show_damage_at(
               offset.first - 22,
               offset.second + 8 + bounce_y[i],
               damage_dealt[8 + player_no],
               start_damage_obj + std::ssize(enemy_locs) * 5 + player_no * 5);
         }
      }

      wait_one_frame();
   }
   // Wait for the numbers for a bit
   for (int i = 0; i < 16; ++i) {
      keypad.update();
      if (keypad.soft_reset_buttons_held()) {
         return should_reset::yes;
      }
      wait_one_frame();
   }
   // Disable the numbers
   for (int i = 0; i < 12 * 5; ++i) {
      using namespace gba::obj_opt;
      gba::obj{start_damage_obj + i}.set_attr0(gba::obj_attr0_options{}.set(display::disable).set(rot_scale::disable));
   }
   return should_reset::no;
}

void update_character_sprites() noexcept
{
   for (const auto& [i, player] : std::views::enumerate(current_data.player_stats)) {
      const gba::obj player_obj{127 - std::ssize(enemy_locs) - i};
      const auto& base_loc = player_locs[i];
      if (player.cur_hp > 0) {
         using namespace gba::obj_opt;
         player_obj.set_attr0(
            gba::obj_attr0_options{}.set(display::enable).set(double_size::disable).set(rot_scale::disable));
         player_obj.set_attr1(gba::obj_attr1_options{}.set(hflip::enable));
         player_obj.set_loc(base_loc.first, base_loc.second);
      }
      else {
         //   pa = x_scale * cos(angle)
         //   pb = y_scale * sin(angle)
         //   pc = x_scale * -sin(angle)
         //   pd = y_scale * cos(angle)

         static constexpr auto deg_to_rad = [](double angle) consteval { return angle * std::numbers::pi / 180.0; };
         static constexpr gba::rot_scale_params test{
            .a = gba::float_to_rot_scale_fixed(-std::cos(deg_to_rad(90))),
            .b = gba::float_to_rot_scale_fixed(-std::sin(deg_to_rad(90))),
            .c = gba::float_to_rot_scale_fixed(-std::sin(deg_to_rad(90))),
            .d = gba::float_to_rot_scale_fixed(std::cos(deg_to_rad(90)))};
         gba::set_obj_rot_scale(2, test);
         using namespace gba::obj_opt;
         player_obj.set_attr0(gba::obj_attr0_options{}.set(double_size::enable).set(rot_scale::enable));
         player_obj.set_attr1(gba::obj_attr1_options{}.set(rot_scale_param::p2));
         player_obj.set_loc(base_loc.first - 1, base_loc.second - 8);
      }
   }
}

should_reset apply_damage_and_show_animations(
   const std::array<int, std::ssize(enemy_locs) + std::ssize(player_locs)>& damage_dealt,
   std::array<combatant, std::ssize(enemy_locs)>& enemies) noexcept
{
   static_vector<int, std::ssize(enemy_locs)> revived_enemies;
   for (auto&& [i, damage, enemy] : std::views::zip(std::views::iota(0), damage_dealt, enemies)) {
      if (damage != show_miss && damage != show_no_damage) {
         const auto start_hp = enemy.cur_hp;
         enemy.cur_hp = std::clamp(enemy.cur_hp - damage, 0, static_cast<int>(enemy.stats.max_hp));
         if (start_hp == 0 && enemy.cur_hp > 0) {
            revived_enemies.push_back(i);
         }
      }
   }
   for (auto&& [damage, player] :
        std::views::zip(damage_dealt | std::views::drop(std::ssize(enemy_locs)), current_data.player_stats)) {
      if (damage != show_miss && damage != show_no_damage) {
         player.cur_hp = std::clamp(player.cur_hp - damage, 0, static_cast<int>(player.stats.max_hp));
      }
   }

   // Do players before showing death animations so that they fall down at the start
   update_character_sprites();

   static_vector<int, std::ssize(enemy_locs)> dying_enemies;
   for (const auto& [i, damage, enemy] : std::views::zip(std::views::iota(0), damage_dealt, enemies)) {
      if (damage > 0 && enemy.cur_hp == 0) {
         dying_enemies.push_back(i);
      }
   }
   if (!dying_enemies.empty() || !revived_enemies.empty()) {
      gba::rot_scale_params death_anim{
         .a = gba::float_to_rot_scale_fixed(1.0), .b = 0, .c = 0, .d = gba::float_to_rot_scale_fixed(1.0)};
      gba::set_obj_rot_scale(1, death_anim);
      for (const auto& enemy_index : dying_enemies) {
         using namespace gba::obj_opt;
         const gba::obj enemy_obj{127 - enemy_index};
         enemy_obj.set_attr0(gba::obj_attr0_options{}.set(double_size::disable).set(rot_scale::enable));
         enemy_obj.set_attr1(gba::obj_attr1_options{}.set(rot_scale_param::p0));
      }

      gba::rot_scale_params revive_anim{
         .a = gba::float_to_rot_scale_fixed(1.0), .b = 0, .c = 0, .d = gba::float_to_rot_scale_fixed(1.0)};
      for (const auto& enemy_index : revived_enemies) {
         using namespace gba::obj_opt;
         const gba::obj enemy_obj{127 - enemy_index};
         enemy_obj.set_attr0(gba::obj_attr0_options{}.set(double_size::disable).set(rot_scale::enable));
         enemy_obj.set_attr1(gba::obj_attr1_options{}.set(rot_scale_param::p1));
      }

      gba::keypad_status keypad;
      for (int i = 0; i < 16; ++i) {
         death_anim.b = 0b0000'0000'0010'0000 * i * i;
         gba::set_obj_rot_scale(0, death_anim);

         revive_anim.b = 0b0000'0000'0010'0000 * 15 * 3 - 0b0000'0000'0010'0000 * i * 3;
         gba::set_obj_rot_scale(1, revive_anim);

         keypad.update();
         if (keypad.soft_reset_buttons_held()) {
            return should_reset::yes;
         }
         if (keypad.r_held()) {
            break;
         }
         wait_one_frame();
      }
   }

   // show/hide enemies as appropriate
   for (const auto& [i, enemy] : std::views::enumerate(enemies)) {
      const gba::obj enemy_obj{127 - i};
      if (enemy.cur_hp > 0) {
         enemy_obj.set_attr0(
            gba::obj_attr0_options{}.set(gba::obj_opt::display::enable).set(gba::obj_opt::rot_scale::disable));
      }
      else {
         enemy_obj.set_attr0(
            gba::obj_attr0_options{}.set(gba::obj_opt::display::disable).set(gba::obj_opt::rot_scale::disable));
      }
   }
   return should_reset::no;
}

void update_hp_mp_displays() noexcept
{
   draw_text_box(text_screen_base, 0, 14, 30, 6);

   for (int i = 0; i < 4; ++i) {
      write_at(text_screen_base, u8"HP", 1, 15 + i);
      write_at(text_screen_base, u8"MP", 9, 15 + i);
   }

   static constexpr int x_offsets[]{1, 9};
   for (const auto&& [y_offset, player] : std::views::enumerate(current_data.player_stats)) {
      const std::uint16_t stats[]{player.cur_hp, player.cur_mp};
      for (const auto&& [x_offset, stat] : std::views::zip(x_offsets, stats)) {
         std::array<char8_t, 5> buf;
         write_num_to_buffer(stat, buf, ' ');
         write_at(text_screen_base, buf, 2 + x_offset, 15 + y_offset);
      }
   }
}

int calc_damage(const combatant& attacker, const combatant& defender, const skill& attack_used) noexcept
{
   const auto hit_stat = attacker.stats.accuracy * attack_used.hit_multiplier;
   const auto evade_stat = defender.stats.evasion * attack_used.evade_multiplier;
   // If evade stat is <= 0 it always hits so ignore this check
   if (evade_stat > 0) {
      const auto hit_per_10k = hit_stat * 10000 / evade_stat;
      const auto random_number = std::uniform_int_distribution<int>{0, 9999}(global_prng);
      if (random_number >= hit_per_10k) {
         return show_miss;
      }
   }

   const auto attack_stat = attacker.get_stat(attack_used.attack_stat());
   const auto defense_stat = defender.get_stat(attack_used.defense_stat());
   const auto base_damage = attack_stat * attack_used.attack_multiplier - defense_stat * attack_used.defense_multiplier;
   if (attack_used.attack_multiplier > 0 && base_damage < 1) {
      return 1;
   }
   else if (attack_used.attack_multiplier <= 0 && base_damage > -1) {
      return -1;
   }
   const auto unsigned_base_damage = static_cast<unsigned>(std::abs(base_damage));
   auto dist = std::uniform_int_distribution<std::uint8_t>{
      attack_used.min_random_multiplier.raw_value(), attack_used.max_random_multiplier.raw_value()};
   const auto initial_unsigned_damage = unsigned_base_damage * damage_mult{damage_mult::from_raw, dist(global_prng)};
   // Force attacks to do not do 0 damage
   const auto unsigned_damage = std::max(std::int32_t{1}, initial_unsigned_damage);
   return base_damage < 0 ? -unsigned_damage : unsigned_damage;
}

bool can_act(int index, const std::array<combatant, std::ssize(enemy_locs)>& enemies) noexcept
{
   const auto& c
      = index < std::ssize(enemies) ? enemies[index] : current_data.player_stats[index - std::ssize(enemies)];
   return c.cur_hp > 0;
}

// The first index is the counter, the second index the turn speed
using speed_info = std::array<std::tuple<unsigned, unsigned>, std::ssize(enemy_locs) + std::ssize(player_locs)>;

// TODO: Better way to represent this 9?
// Take the speed_info by value since a copy would end up being made anyways
std::array<int, 9> produce_turn_prediction(
   speed_info info, const std::array<combatant, std::ssize(enemy_locs)>& enemies, int start_loc) noexcept
{
   std::array<int, 9> to_ret;
   to_ret[0] = start_loc;
   std::size_t write_index = 1;
   // This code is copy/pasted basically, is there a way to combine it with the actual turn calculation?
   while (true) {
      for (auto&& [index, info] : std::views::enumerate(info) | std::views::drop(start_loc + 1)) {
         auto&& [counter, speed] = info;
         counter += speed;
         if (counter >= speed_mod) {
            counter %= speed_mod;
            speed = index < std::ssize(enemies) ? enemies[index].stats.speed
                                                : current_data.player_stats[index - std::ssize(enemies)].stats.speed;
            if (can_act(index, enemies)) {
               to_ret[write_index] = index;
               write_index += 1;
               if (write_index == to_ret.size()) {
                  return to_ret;
               }
            }
         }
      }
      start_loc = -1;
   }
}

void draw_turn_prediction(const std::array<int, 9>& turn_prediction) noexcept
{
   for (const auto& [i, turn_index] : std::views::enumerate(turn_prediction)) {
      if (turn_index < std::ssize(enemy_locs)) {
         std::array<char8_t, 2> turn_text;
         write_num_to_buffer(1 + turn_index, turn_text, u8'M');
         write_at(turn_screen_base, turn_text, screen_tile_width - 3, 4 + i);
      }
      else {
         const auto write_loc = screen_tile_width - 3 + 32 * (4 + i);
         gba::bg_screen_loc16(turn_screen_base)[write_loc] = ' ';
         gba::bg_screen_loc16(turn_screen_base)[write_loc + 1]
            = gba::make_tile(128, turn_index, gba::obj_opt::vflip::disable, gba::obj_opt::hflip::enable);
      }
   }
}

std::optional<turn_result> do_target_selection(
   gba::keypad_status& keypad,
   const std::array<combatant, std::ssize(enemy_locs)>& enemies,
   const std::array<std::uint16_t, std::ssize(enemy_locs)>& battle_enemies,
   int current_player_menu,
   const skill& skill_used,
   int8_t& memory_cursor) noexcept
{
   keypad.update();
   if (skill_used.targetting_type == target_type::single) {
      const auto select_result = select_single_target(
         keypad,
         enemies,
         battle_enemies,
         skill_used.default_targetting(),
         skill_used.dead_targetting_type(),
         memory_cursor);
      clear_top_textbox();

      if (std::holds_alternative<soft_reset>(select_result)) {
         return soft_reset{};
      }
      else if (std::holds_alternative<single_target_choice>(select_result)) {
         memory_cursor = std::get_if<single_target_choice>(&select_result)->index;
         return user_skill_and_target{
            current_data.player_stats[current_player_menu],
            skill_used,
            *std::get_if<single_target_choice>(&select_result)};
      }
      else if (std::holds_alternative<b_pressed>(select_result)) {
         return {};
      }
      else if (std::holds_alternative<no_valid_targets>(select_result)) {
         display_top_text_in_box(u8"No valid targets!");
         if (wait_for_a_press(keypad) == should_reset::yes) {
            return soft_reset{};
         }
         clear_top_textbox();
         return {};
      }
   }
   else if (skill_used.targetting_type == target_type::party) {
      const auto base_target
         = memory_cursor == -1 ? skill_used.default_targetting() : static_cast<default_target>(memory_cursor);
      const auto select_result = select_party_target(keypad, enemies, base_target, skill_used.dead_targetting_type());
      clear_top_textbox();

      if (std::holds_alternative<soft_reset>(select_result)) {
         return soft_reset{};
      }
      else if (std::holds_alternative<party_target_choice>(select_result)) {
         return user_skill_and_target{
            current_data.player_stats[current_player_menu],
            skill_used,
            *std::get_if<party_target_choice>(&select_result)};
      }
      else if (std::holds_alternative<b_pressed>(select_result)) {
         return {};
      }
      else if (std::holds_alternative<no_valid_targets>(select_result)) {
         display_top_text_in_box(u8"No valid targets!");
         if (wait_for_a_press(keypad) == should_reset::yes) {
            return soft_reset{};
         }
         clear_top_textbox();
         return {};
      }
   }
   else if (skill_used.targetting_type == target_type::self) {
      // This feels kinda hacky but I guess it works
      const auto arrow_obj = gba::obj{start_player_arrow_obj + current_player_menu};
      arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable));
      display_player_name_in_top_textbox(current_player_menu);
      while (true) {
         wait_one_frame();
         keypad.update();

         if (keypad.b_pressed()) {
            clear_top_textbox();
            arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
            return {};
         }
         else if (keypad.soft_reset_buttons_held()) {
            return soft_reset{};
         }
         else if (keypad.a_pressed()) {
            return user_skill_and_target{
               current_data.player_stats[current_player_menu],
               skill_used,
               self_target_choice{static_cast<int>(std::ssize(enemy_locs) + current_player_menu)}};
         }
      }
   }
   else if (skill_used.targetting_type == target_type::all) {
      bool has_target = false;
      // same as above, hacky but it works
      for (const auto& [i, enemy] : std::views::enumerate(enemies)) {
         if (can_target(enemy, skill_used.dead_targetting_type())) {
            const auto arrow_obj = gba::obj{start_enemy_arrow_obj + i};
            arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable));
            has_target = true;
         }
      }
      for (const auto& [i, player] : std::views::enumerate(current_data.player_stats)) {
         if (can_target(player, skill_used.dead_targetting_type())) {
            const auto arrow_obj = gba::obj{start_player_arrow_obj + i};
            arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable));
            has_target = true;
         }
      }

      if (!has_target) {
         display_top_text_in_box(u8"No valid targets!");
         if (wait_for_a_press(keypad) == should_reset::yes) {
            return soft_reset{};
         }
         clear_top_textbox();
         return {};
      }
      else {
         display_top_text_in_box(u8"Everyone applicable");
         while (true) {
            wait_one_frame();
            keypad.update();
            if (keypad.b_pressed()) {
               clear_top_textbox();
               for (int i = 0; i < std::ssize(enemy_locs) + std::ssize(player_locs); ++i) {
                  const auto arrow_obj = gba::obj{start_enemy_arrow_obj + i};
                  arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
               }
               return {};
            }
            else if (keypad.soft_reset_buttons_held()) {
               return soft_reset{};
            }
            else if (keypad.a_pressed()) {
               return user_skill_and_target{
                  current_data.player_stats[current_player_menu], skill_used, all_target_choice{}};
            }
         }
      }
   }
   std::unreachable();
};

// It feels like this should maybe be able to be used for items as well but meh
std::optional<turn_result> skill_use_menu(
   gba::keypad_status& keypad,
   const std::array<combatant, std::ssize(enemy_locs)>& enemies,
   const std::array<std::uint16_t, std::ssize(enemy_locs)>& battle_enemies,
   int current_player_menu,
   const std::array<skill_indexes, max_skills_per_char>& skill_list,
   speed_info s_info,
   std::array<std::int8_t, 4>& cursor_memory,
   std::array<std::array<std::int8_t, max_skills_per_char>, 4>& targetting_memory) noexcept
{
   static constexpr auto display_skills
      = [](const std::array<skill_indexes, max_skills_per_char>& skill_list) noexcept {
           for (const auto&& [i, s] : std::views::enumerate(skill_list)) {
              if (s != skill_indexes::attack) {
                 write_at(text_screen_base, skills[std::to_underlying(s)].name, screen_tile_width - 20 + 1, 15 + i);
              }
              else {
                 write_at(text_screen_base, u8"(none)", screen_tile_width - 20 + 1, 15 + i);
              }
           }
        };
   while (true) {
      draw_text_box(text_screen_base, screen_tile_width - 21, 14, 21, 6);
      display_skills(skill_list);
      constinit static const std::array<skill_indexes, max_skills_per_char>* static_skill_list_ptr{};
      constinit static speed_info* static_speed_info{};
      constinit static int static_start_index{};
      constinit static const std::array<combatant, std::ssize(enemy_locs)>* static_enemies{};
      constinit static std::int8_t static_last_choice{};
      static_skill_list_ptr = &skill_list;
      static_speed_info = &s_info;
      static_start_index = current_player_menu;
      static_enemies = &enemies;
      static_last_choice = -1;

      static constexpr auto display_mp_and_cost = [](std::int8_t choice) {
         draw_text_box(stats_screen_base, 0, screen_tile_height - 6, 9, 6);
         write_at(stats_screen_base, u8"Cur MP:", 1, screen_tile_height - 5);
         write_at(stats_screen_base, u8"Cost:", 1, screen_tile_height - 3);

         const auto cur_mp = current_data.player_stats[static_start_index].cur_mp;
         const auto cost = skills[std::to_underlying((*static_skill_list_ptr)[choice])].mp_cost;
         for (const auto [i, info] : std::views::enumerate(std::array{cur_mp, cost})) {
            buffer_for_unsigned_num<std::remove_cvref_t<decltype(info)>> buf;
            write_num_to_buffer(info, buf, ' ');
            write_at_n(stats_screen_base, buf.data(), buf.size(), 3, screen_tile_height - 4 + i * 2);
         }
      };

      display_mp_and_cost(cursor_memory[current_player_menu]);
      const auto skill_choice = do_selection(
         text_screen_base,
         screen_tile_width - 20,
         15,
         menu_back_out::allowed,
         std::ssize(item_skills),
         &cursor_memory[current_player_menu],
         1,
         [](std::int8_t choice) {
            if (static_last_choice != choice) {
               const skill& cur_skill = skills[std::to_underlying((*static_skill_list_ptr)[choice])];
               if (cur_skill.description) {
                  display_top_text_in_box(
                     {cur_skill.description, static_cast<std::size_t>(u8strlen(cur_skill.description))});
               }
               else {
                  draw_text_box(text_screen_base, 0, 0, screen_tile_width, 3);
               }
               std::get<1>((*static_speed_info)[std::ssize(enemy_locs) + static_start_index])
                  = cur_skill.speed_multiplier() * current_data.player_stats[static_start_index].stats.speed;
               draw_turn_prediction(produce_turn_prediction(
                  *static_speed_info, *static_enemies, std::ssize(enemy_locs) + static_start_index));
               display_mp_and_cost(choice);
            }
            static_last_choice = choice;
            return should_exit::no;
         });
      clear_screen(stats_screen_base);
      if (skill_choice == menu_choice::b_pressed) {
         clear_top_textbox();
         return {};
      }
      else if (skill_choice == menu_choice::soft_reset_pressed) {
         return soft_reset{};
      }
      else if (skill_list[skill_choice] != skill_indexes::attack) {
         const auto& skill_used = skills[std::to_underlying(skill_list[skill_choice])];
         if (skill_used.mp_cost > current_data.player_stats[current_player_menu].cur_mp) {
            if (display_insufficient_mp(keypad) == should_reset::yes) {
               return soft_reset{};
            }
         }
         else {
            if (
               const auto result = do_target_selection(
                  keypad,
                  enemies,
                  battle_enemies,
                  current_player_menu,
                  skill_used,
                  targetting_memory[current_player_menu][skill_choice])) {
               // MP deduction is handled later - no need do to it now
               return *result;
            }
         }
      }
   }
}

should_reset play_battle_animation(
   const skill& skill_used,
   std::array<combatant, 8>& enemies,
   gba::keypad_status& keypad,
   const target& t,
   int start_obj,
   int obj_tile,
   int palette_no) noexcept
{
   struct play_info {
      int x;
      int y;
      int frame = 0;
      int keyframe = 0;
   };
   std::array<play_info, 12> play_infos;

   const auto& to_play = *skill_used.anim;
   // Fill in the locations
   for (const auto&& [i, loc] : std::views::enumerate(enemy_locs)) {
      play_infos[i].x = loc.first + to_play.enemy_start_x_offset;
      play_infos[i].y = loc.second + to_play.enemy_start_y_offset;
   }
   for (const auto&& [i, loc] : std::views::enumerate(player_locs)) {
      play_infos[std::size(enemy_locs) + i].x = loc.first + to_play.player_start_x_offset;
      play_infos[std::size(enemy_locs) + i].y = loc.second + to_play.player_start_y_offset;
   }

   const auto set_obj_x_y = [&](int index, int x, int y) noexcept {
      using namespace gba::obj_opt;
      const auto obj = gba::obj{start_obj + index};
      obj.set_x_and_attr1(x, gba::obj_attr1_options{}.set(size::s32x32).set(hflip{index >= std::ssize(enemy_locs)}));
      obj.set_y_and_attr0(
         y, gba::obj_attr0_options{}.set(shape::square).set(colors_pal::c16_p16).set(display::enable));
      obj.set_tile_and_attr2(
         obj_tile, gba::obj_attr2_options{}.set(palette_num{palette_no}).set(priority::p2));
   };

   const auto load_graphics = [&](int index) noexcept {
      const auto offset_size = 32 * 32 / tile_uint32_size;
      const auto keyframe_no = play_infos[index].keyframe;
      const auto frame_graphics = to_play.keyframes[keyframe_no].frame_graphics;
      gba::dma3_copy(
         to_play.graphics + offset_size * frame_graphics,
         to_play.graphics + (1 + frame_graphics) * offset_size,
         gba::obj_tile_addr32(obj_tile));
   };

   const auto step_single = [&](int index) noexcept -> bool {
      if (!can_target(
             index >= std::ssize(enemy_locs) ? current_data.player_stats[index - std::ssize(enemy_locs)]
                                             : enemies[index],
             skill_used.dead_targetting_type())) {
         return false;
      }
      // This is a bit wasteful, as it copies the graphics for each target
      // but it's complicated to conditionally load for only one target,
      // and this shouldn't have a noticable impact on performance
      load_graphics(index);
      auto& info = play_infos[index];
      set_obj_x_y(index, info.x, info.y);
      const auto& keyframe = to_play.keyframes[info.keyframe];
      const auto x_change = keyframe.delta_x;
      // negate the x change for players
      info.x += index >= std::ssize(enemy_locs) ? -x_change : x_change;
      info.y += keyframe.delta_y;
      info.frame += 1;
      if (info.frame >= keyframe.duration) {
         info.frame = 0;
         info.keyframe += 1;
      }
      return info.keyframe >= std::ssize(to_play.keyframes);
   };

   const auto dummy = on_scope_exit{[&]() {
      for (const auto&& i : std::views::iota(0, std::ssize(enemy_locs) + std::ssize(player_locs))) {
         gba::obj{start_obj + i}.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
      }
   }};

   const auto target_visitor = overload_set{
      [&](single_target_choice choice) noexcept {
         return step_single(choice.index);
      },
      [&](party_target_choice choice) noexcept {
         if (choice.targetting_enemies) {
            return [&]<std::size_t... I>(std::index_sequence<I...>) {
               return (step_single(I) || ...);
            }(std::make_index_sequence<std::size(enemy_locs)>{});
         }
         else {
            return [&]<std::size_t... I>(std::index_sequence<I...>) {
               return (step_single(std::size(enemy_locs) + I) || ...);
            }(std::make_index_sequence<std::size(player_locs)>{});
         }
      },
      [&](all_target_choice) noexcept {
         return [&]<std::size_t... I>(std::index_sequence<I...>) {
            return (step_single(I) || ...);
         }(std::make_index_sequence<std::size(enemy_locs) + std::size(player_locs)>{});
      },
      [&](self_target_choice choice) noexcept {
         return step_single(choice.index);
      }};

   // init frame
   std::ranges::copy(to_play.palette, gba::obj_palette_addr32(palette_no));

   while (true) {
      keypad.update();
      if (keypad.r_held()) {
         return should_reset::no;
      }
      else if (keypad.a_pressed()) {
         return should_reset::no;
      }
      else if (keypad.soft_reset_buttons_held()) {
         return should_reset::yes;
      }

      if (std::visit(target_visitor, t)) {
         break;
      }

      wait_one_frame();
   }

   return should_reset::no;
}

} // end anonymous namespace

battle_result do_battle(events::battle_names battle) noexcept
{
   // Reset targetting memory
   attack_memory_cursor = default_target_cursor_memory;
   std::ranges::fill(skill_target_cursor_memory, default_target_cursor_memory);
   std::ranges::fill(magic_target_cursor_memory, default_target_cursor_memory);
   std::ranges::fill(item_target_cursor_memory, default_target_cursor_memory);

   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(gba::lcd_options{}.set(forced_blank::on));
   }

   gba::keypad_status keypad;
   keypad.update();
   keypad.update();
   disable_all_sprites();

   clear_screen(text_screen_base);

   const auto battle_no = std::to_underlying(battle);
   const auto& battle_enemies = battles[battle_no].enemy_indexes;
   const auto& battle_bg = *battles[battle_no].background;
   std::array<combatant, std::ssize(enemy_locs)> enemies;
   std::ranges::transform(battle_enemies, enemies.begin(), [](const auto& i) noexcept {
      if (i != static_cast<std::uint16_t>(enemy_indexes::no_enemy)) {
         const auto& s = enemy_information[i].stats;
         return combatant{.cur_hp = s.max_hp, .cur_mp = s.max_mp, .stats = s};
      }
      else {
         return combatant{.cur_hp = 0, .cur_mp = 0, .stats = {}};
      }
   });

   {
      using namespace gba::bg_opt;
      gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::bg_palette_addr32(0));
      gba::dma3_copy(std::begin(bg_pal0::font), std::end(bg_pal0::font), gba::bg_char_tile_loc32(0));
      gba::dma3_copy(std::begin(battle_bg.palette), std::end(battle_bg.palette), gba::bg_palette_addr32(1));
      background_bg.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(background_screen_base).set(priority::p3));
      background_bg.set_scroll(0, 0);
      text_bg.set_options(gba::bg_options{}.set(screen_size::text_256x256).set(text_screen_base).set(priority::p1));
      text_bg.set_scroll(0, 0);
      turn_bg.set_options(gba::bg_options{}.set(screen_size::text_256x256).set(turn_screen_base).set(priority::p2));
      turn_bg.set_scroll(0, 0);
      stats_bg.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(stats_screen_base).set(priority::p0));
      stats_bg.set_scroll(0, 0);
      // setup the background tiles
      gba::dma3_copy(std::begin(battle_bg.graphic), std::end(battle_bg.graphic), gba::bg_char_tile_loc32(129));
      const auto start_bg_tile = gba::bg_screen_loc16(background_screen_base);
      for (int y = 0; y < 14; ++y) {
         std::ranges::iota(start_bg_tile + y * 32, start_bg_tile + y * 32 + 30, 129 + y * 30);
      }
      std::ranges::fill(start_bg_tile + 14 * 32, start_bg_tile + 32 * 32, '\0');
      // clear other backgrounds
      clear_screen(text_screen_base);
      clear_screen(turn_screen_base);
      clear_screen(stats_screen_base);
   }

   // set background color to black
   *gba::bg_palette_addr16(0) = gba::make_gba_color(0x00, 0x00, 0x00);
   // also fill last sprite palette to be black
   std::ranges::fill(gba::obj_palette_addr16(15), gba::obj_palette_addr16(15) + 16, 0);

   // Due to weirdness with sprites on the same priority layers we put these sprites at the end of
   // the list so the damage numbers can appear on top of them with the same priority
   // Copy in enemy sprites and palettes
   for (const auto&& [i, loc, enemy_index] : std::views::zip(std::views::iota(0), enemy_locs, battle_enemies)) {
      using namespace gba::obj_opt;
      if (enemies[i].cur_hp != 0) {
         const auto& enemy_pal = enemy_information[enemy_index].palette;
         const auto& enemy_sprite = enemy_information[enemy_index].sprite;
         const auto enemy_obj = gba::obj{127 - i};
         enemy_obj.set_attr0(gba::obj_attr0_options{}.set(shape::square).set(display::enable));
         enemy_obj.set_attr1(gba::obj_attr1_options{}.set(size::s32x32).set(vflip::disable).set(hflip::disable));
         enemy_obj.set_loc(loc.first, loc.second);
         enemy_obj.set_tile_and_attr2(16 * i, gba::obj_attr2_options{}.set(palette_num{i}).set(priority::p2));
         gba::dma3_copy(std::begin(enemy_pal), std::end(enemy_pal), gba::obj_palette_addr32(i));
         gba::dma3_copy(std::begin(enemy_sprite), std::end(enemy_sprite), gba::obj_tile_addr32(16 * i));
      }
   }

   // Copy in player sprites and palettes
   for (const auto&& [i, loc] : std::views::enumerate(player_locs)) {
      using namespace gba::obj_opt;
      const auto player_obj = gba::obj{static_cast<int>(127 - i - std::ssize(enemy_locs))};
      player_obj.set_attr0(gba::obj_attr0_options{}.set(display::enable).set(shape::vertical));
      player_obj.set_attr1(gba::obj_attr1_options{}.set(size::v8x16).set(vflip::disable).set(hflip::disable));
      player_obj.set_attr2(gba::obj_attr2_options{}.set(palette_num{8 + i}).set(priority::p2));
      player_obj.set_loc(loc.first, loc.second);
      // We do this to set-up the player graphics
      obj_animation_handler dummy{
         player_obj, static_cast<std::uint16_t>(16 * 8 + i * 2), animations::walk_left_idle, obj_pal0::snake_walk};
      (void)dummy;
   }
   // Set 128th tile to be the snake head
   const auto start_head = &obj_pal0::snake_walk[animations::walk_left_idle[0].graphic_offset];
   gba::dma3_copy(start_head, start_head + 8, gba::bg_char_tile_loc32(128));
   // change the transparent background to a white one (hacky)
   for (int i = 0; i < 8 * 2; ++i) {
      const auto loc = gba::bg_char_tile_loc16(128) + i;
      if ((*loc & 0xF000) == 0) {
         *loc |= 0x3000;
      }
      if ((*loc & 0x0F00) == 0) {
         *loc |= 0x0300;
      }
      if ((*loc & 0x00F0) == 0) {
         *loc |= 0x0030;
      }
      if ((*loc & 0x000F) == 0) {
         *loc |= 0x0003;
      }
   }

   // TODO: Dynamic player palettes?
   for (const auto& pal_func : {gba::obj_palette_addr32, gba::bg_palette_addr32}) {
      gba::dma3_copy(std::begin(obj_pal0::palette), std::end(obj_pal0::palette), pal_func(8));
      gba::dma3_copy(std::begin(obj_pal1::palette), std::end(obj_pal1::palette), pal_func(9));
      gba::dma3_copy(std::begin(obj_pal2::palette), std::end(obj_pal2::palette), pal_func(10));
      gba::dma3_copy(std::begin(obj_pal3::palette), std::end(obj_pal3::palette), pal_func(11));
   }

   update_character_sprites();

   // copy arrow and damage numbers into sprite tiles
   const auto arrow_tile_loc = gba::obj_tile_addr32(start_free_sprite_tile);
   const auto arrow_graphics = std::begin(bg_pal0::font) + arrow_no_background * tile_uint32_size;
   const auto hollow_arrow_graphics = std::begin(bg_pal0::font) + arrow_hollow_no_background * tile_uint32_size;
   const auto transparent_zero_graphics = std::begin(bg_pal0::font) + damage_numbers_start * tile_uint32_size;
   std::copy(arrow_graphics, arrow_graphics + tile_uint32_size, arrow_tile_loc);
   std::copy(hollow_arrow_graphics, hollow_arrow_graphics + tile_uint32_size, arrow_tile_loc + tile_uint32_size);
   std::copy(
      transparent_zero_graphics,
      transparent_zero_graphics + tile_uint32_size * battle_graphics_length,
      arrow_tile_loc + tile_uint32_size * 2);
   std::copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::obj_palette_addr32(12));

   // Setup arrows to be shown (which can be disabled/enabled)
   // enemies
   const auto start_enemy_arrow_obj = start_free_obj;
   const auto start_player_arrow_obj = start_free_obj + std::ssize(enemy_locs);
   const auto start_player_hollow_obj = start_free_obj + std::ssize(enemy_locs) + 4;
   const auto set_arrow_at_loc = [](int arrow_obj_no, int x, int y) noexcept {
      using namespace gba::obj_opt;
      const gba::obj arrow_obj{arrow_obj_no};
      arrow_obj.set_loc(x, y);
      arrow_obj.set_tile(tile_arrow);
      arrow_obj.set_attr0(gba::obj_attr0_options{}.set(shape::square).set(display::disable));
      arrow_obj.set_attr1(gba::obj_attr1_options{}.set(size::s8x8).set(vflip::disable).set(hflip::disable));
      arrow_obj.set_attr2(gba::obj_attr2_options{}.set(palette_num::p12).set(priority::p0));
   };

   for (const auto&& [i, offset] : std::views::enumerate(enemy_locs)) {
      set_arrow_at_loc(start_enemy_arrow_obj + i, offset.first - 8, offset.second + 16 - 4);
   }

   // players, including hollow arrows for when selecting their actions
   for (const auto&& [i, offset] : std::views::enumerate(player_locs)) {
      set_arrow_at_loc(start_player_arrow_obj + i, offset.first - 8, offset.second + 8 - 4);
      set_arrow_at_loc(start_player_hollow_obj + i, offset.first - 8, offset.second + 8 - 4);
      const gba::obj hollow_arrow{start_player_hollow_obj + i};
      hollow_arrow.set_tile(tile_hollow_arrow);
   }

   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(
         gba::lcd_options{}
            .set(display_bg0::on)
            .set(display_bg1::on)
            .set(display_bg2::off)
            .set(display_bg3::on)
            .set(display_obj::on)
            .set(bg_mode::mode_0)
            .set(forced_blank::off)
            .set(obj_char_mapping::one_dimensional));
   }

   draw_text_box(turn_screen_base, screen_tile_width - 4, 3, 4, 11);

   update_hp_mp_displays();

   static constexpr auto first_damage_obj = start_free_obj + std::ssize(enemy_locs) + std::ssize(player_locs) + 4;

   speed_info counter_and_speed;
   auto item_counts = current_data.items_owned;

   // take the speed_info by value since we'd end up making a copy of it anyways
   const auto player_turn = [&](int current_player_menu, const speed_info& speeds) noexcept -> turn_result {
      // Turn on turn prediction layer and then turn it off when the turn is over
      gba::lcd.set_options(gba::preserve, gba::lcd_options{}.set(gba::lcd_opt::display_bg2::on));
      auto dummy = on_scope_exit{
         []() { gba::lcd.set_options(gba::preserve, gba::lcd_options{}.set(gba::lcd_opt::display_bg2::off)); }};

      while (true) {
         // Redraw each time in-case skills changed it
         draw_turn_prediction(produce_turn_prediction(speeds, enemies, current_player_menu + std::ssize(enemy_locs)));
         // In case of menus and such
         update_hp_mp_displays();

         static constexpr const char8_t* menu_opt[]{u8"Attack", u8"Skill", u8"Magic", u8"Item"};
         enum struct choice {
            attack_choice,
            skill_choice,
            magic_choice,
            item_choice
         };

         draw_text_box(text_screen_base, screen_tile_width - 1 - 8, 14, 9, 6);
         const gba::obj hollow_arrow{start_player_hollow_obj + current_player_menu};
         hollow_arrow.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable));
         const auto base_choice = do_menu(
            text_screen_base,
            screen_tile_width - 1 - 7,
            15,
            menu_back_out::forbidden,
            menu_opt,
            &current_data.battle_memory_cursor[current_player_menu],
            [](std::int8_t) {
               constinit static gba::keypad_status keypad;
               keypad.update();
               // pass when L is pressed
               if (keypad.l_pressed()) {
                  return should_exit::yes;
               }
               return should_exit::no;
            });
         hollow_arrow.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
         keypad.update();

         // L was pressed - pass turn
         if (base_choice == menu_choice::callback_exited) {
            return user_skill_and_target{
               current_data.player_stats[current_player_menu],
               skills[std::to_underlying(skill_indexes::pass)],
               self_target_choice{current_player_menu}};
         }
         else if (base_choice == menu_choice::soft_reset_pressed) {
            return soft_reset{};
         }

         const auto result = [&]() noexcept -> std::optional<turn_result> {
            switch (static_cast<choice>(base_choice)) {
               using enum choice;
            case attack_choice:
               return do_target_selection(
                  keypad,
                  enemies,
                  battle_enemies,
                  current_player_menu,
                  skills[std::to_underlying(skill_indexes::attack)],
                  attack_memory_cursor[current_player_menu]);
            case skill_choice:
               return skill_use_menu(
                  keypad,
                  enemies,
                  battle_enemies,
                  current_player_menu,
                  current_data.player_skills[current_player_menu],
                  speeds,
                  current_data.skill_cursor_memory,
                  skill_target_cursor_memory);
            case magic_choice:
               return skill_use_menu(
                  keypad,
                  enemies,
                  battle_enemies,
                  current_player_menu,
                  current_data.player_magic[current_player_menu],
                  speeds,
                  current_data.magic_cursor_memory,
                  magic_target_cursor_memory);
            case item_choice: {
               while (true) {
                  draw_text_box(text_screen_base, screen_tile_width - 21, 14, 21, 6);
                  display_items(text_screen_base, screen_tile_width - 20 + 1, 15, item_counts);
                  const auto item_choice = do_selection(
                     text_screen_base,
                     screen_tile_width - 20,
                     15,
                     menu_back_out::allowed,
                     std::ssize(item_skills),
                     &current_data.item_cursor_memory[current_player_menu],
                     1,
                     [](std::int8_t choice) {
                        const skill& cur_item = skills[std::to_underlying(item_skills[choice])];
                        display_top_text_in_box(
                           {cur_item.description, static_cast<std::size_t>(u8strlen(cur_item.description))});
                        return should_exit::no;
                     });
                  if (item_choice == menu_choice::b_pressed) {
                     clear_top_textbox();
                     return {};
                  }
                  else if (item_choice == menu_choice::soft_reset_pressed) {
                     return soft_reset{};
                  }
                  else if (item_counts[item_choice] > 0) {
                     if (
                        const auto result = do_target_selection(
                           keypad,
                           enemies,
                           battle_enemies,
                           current_player_menu,
                           skills[std::to_underlying(item_skills[item_choice])],
                           item_target_cursor_memory[current_player_menu][item_choice])) {
                        item_counts[item_choice] -= 1;
                        return *result;
                     }
                  }
               }
            }
            }
            std::unreachable();
         }();

         if (result) {
            return *result;
         }
      }
   };

   std::array<std::tuple<int, enemy_ai_parameters>, std::size(enemy_locs)> enemy_ai_index_and_params;
   for (auto&& [i, info] : std::views::enumerate(enemy_ai_index_and_params)) {
      auto&& [index, params] = info;
      index = 0;
      params.target_index = i;
   }

   const auto enemy_turn = [&](int current_enemy_turn) noexcept -> turn_result {
      const auto& enemy_info = enemy_information[battle_enemies[current_enemy_turn]];
      auto& [ai_index, params] = enemy_ai_index_and_params[current_enemy_turn];
      while (true) {
         if (ai_index >= std::ssize(enemy_info.ai)) {
            ai_index = 0;
         }
         const auto [next_index, result] = do_enemy_ai(enemy_info.ai, ai_index, enemies, current_enemy_turn, params);
         ai_index = next_index;
         const auto ai_visitor = overload_set{
            [&](turn_reset) -> std::optional<turn_result> {
               ai_index = 0;
               return {};
            },
            [&](const display_text& t) -> std::optional<turn_result> {
               display_top_text_in_box(t.text);
               if (wait_for_a_press(keypad) == should_reset::yes) {
                  return soft_reset{};
               }
               clear_top_textbox();
               return {};
            },
            [&](const user_skill_and_target& info) -> std::optional<turn_result> {
               const auto& [user, skill_to_use, target] = info;
               if (skill_to_use.name) {
                  display_top_text_in_box({skill_to_use.name, static_cast<std::size_t>(u8strlen(skill_to_use.name))});
               }
               // Blink enemy
               const auto enemy_obj = gba::obj{127 - current_enemy_turn};
               for (const auto pal : {15, current_enemy_turn, 15}) {
                  enemy_obj.set_attr2(gba::obj_attr2_options{}.set(gba::obj_opt::palette_num{pal}));
                  for (int i = 0; i < 6; ++i) {
                     wait_one_frame();
                     keypad.update();
                     if (keypad.soft_reset_buttons_held()) {
                        return soft_reset{};
                     }
                  }
               }
               enemy_obj.set_attr2(gba::obj_attr2_options{}.set(gba::obj_opt::palette_num{current_enemy_turn}));
               clear_top_textbox();
               return info;
            }};
         if (const auto res = std::visit(ai_visitor, result)) {
            return *res;
         }
      }
   };

   const auto handle_turn = [&](int index, const speed_info& speeds) noexcept -> turn_result {
      return index < std::ssize(enemy_locs) ? enemy_turn(index) : player_turn(index - std::ssize(enemy_locs), speeds);
   };

   const auto handle_skill_usage = [&](const user_skill_and_target& info) noexcept -> should_reset {
      const auto& [user, skill_used, target] = info;

      // disable all arrows
      for (int i = 0; i < std::ssize(enemy_locs) + std::ssize(player_locs); ++i) {
         const auto arrow_obj = gba::obj{start_enemy_arrow_obj + i};
         arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
      }

      // Special case for pass
      if (&skill_used == &skills[std::to_underlying(skill_indexes::pass)]) {
         return should_reset::no;
      }

      std::array<int, std::ssize(enemy_locs) + std::ssize(player_locs)> damage_numbers;
      std::ranges::fill(damage_numbers, show_no_damage);
      const auto target_visitor = overload_set{
         [&](single_target_choice target) noexcept {
            const auto& skill_target = target.index < std::ssize(enemy_locs)
                                        ? enemies[target.index]
                                        : current_data.player_stats[target.index - std::ssize(enemy_locs)];
            damage_numbers[target.index] = calc_damage(user, skill_target, skill_used);
            if (skill_used.anim) {
               return play_battle_animation(
                  skill_used, enemies, keypad, target, first_damage_obj, start_battle_anim_tile, 14);
            }
            return should_reset::no;
         },
         [&](party_target_choice target) noexcept {
            if (target.targetting_enemies) {
               for (const auto& [i, enemy] : std::views::enumerate(enemies)) {
                  if (can_target(enemy, skill_used.dead_targetting_type())) {
                     damage_numbers[i] = calc_damage(user, enemy, skill_used);
                  }
               }
               if (skill_used.anim) {
                  return play_battle_animation(
                     skill_used, enemies, keypad, target, first_damage_obj, start_battle_anim_tile, 14);
               }
               return should_reset::no;
            }
            else {
               for (const auto& [i, player] : std::views::enumerate(current_data.player_stats)) {
                  if (can_target(player, skill_used.dead_targetting_type())) {
                     damage_numbers[std::ssize(enemy_locs) + i] = calc_damage(user, player, skill_used);
                  }
               }
               if (skill_used.anim) {
                  return play_battle_animation(
                     skill_used, enemies, keypad, target, first_damage_obj, start_battle_anim_tile, 14);
               }
               return should_reset::no;
            }
         },
         [&](all_target_choice) noexcept {
            for (const auto& [i, enemy] : std::views::enumerate(enemies)) {
               if (can_target(enemy, skill_used.dead_targetting_type())) {
                  damage_numbers[i] = calc_damage(user, enemy, skill_used);
               }
            }
            for (const auto& [i, player] : std::views::enumerate(current_data.player_stats)) {
               if (can_target(player, skill_used.dead_targetting_type())) {
                  damage_numbers[std::ssize(enemy_locs) + i] = calc_damage(user, player, skill_used);
               }
            }
            if (skill_used.anim) {
               return play_battle_animation(
                  skill_used, enemies, keypad, target, first_damage_obj, start_battle_anim_tile, 14);
            }
            return should_reset::no;
         },
         [&](self_target_choice target) noexcept {
            damage_numbers[target.index] = calc_damage(user, user, skill_used);
            if (skill_used.anim) {
               return play_battle_animation(
                  skill_used, enemies, keypad, target, first_damage_obj, start_battle_anim_tile, 14);
            }
            return should_reset::no;
         }};

      if (std::visit(target_visitor, target) == should_reset::yes) {
         return should_reset::yes;
      }
      if (show_damage_numbers(damage_numbers, first_damage_obj) == should_reset::yes) {
         return should_reset::yes;
      }
      if (apply_damage_and_show_animations(damage_numbers, enemies) == should_reset::yes) {
         return should_reset::yes;
      }
      update_hp_mp_displays();

      return should_reset::no;
   };

   for (auto&& [i, c] : std::views::enumerate(enemies)) {
      auto dist = std::uniform_int_distribution<std::uint8_t>{
         min_starting_speed_mult.raw_value(), max_starting_speed_mult.raw_value()};
      counter_and_speed[i]
         = {c.stats.speed * starting_speed_mult{starting_speed_mult::from_raw, dist(global_prng)}, c.stats.speed};
   }
   for (auto&& [i, c] : std::views::enumerate(current_data.player_stats)) {
      auto dist = std::uniform_int_distribution<std::uint8_t>{
         min_starting_speed_mult.raw_value(), max_starting_speed_mult.raw_value()};
      counter_and_speed[std::ssize(enemies) + i]
         = {c.stats.speed * starting_speed_mult{starting_speed_mult::from_raw, dist(global_prng)}, c.stats.speed};
   }

   while (true) {
      static constexpr auto add_hp = [](int total_hp, const combatant& c) noexcept { return total_hp + c.cur_hp; };

      for (auto&& [index, info] : std::views::enumerate(counter_and_speed)) {
         auto&& [counter, speed] = info;
         counter += speed;
         if (counter >= speed_mod) {
            counter %= speed_mod;
            if (can_act(index, enemies)) {
               // Reset speed
               speed = index < std::ssize(enemies) ? enemies[index].stats.speed
                                                   : current_data.player_stats[index - std::ssize(enemies)].stats.speed;
               const auto result = handle_turn(index, counter_and_speed);
               if (std::holds_alternative<soft_reset>(result)) {
                  return battle_result::soft_reset;
               }
               else if (const auto* info = std::get_if<user_skill_and_target>(&result)) {
                  // disable all arrows and erase textbox
                  clear_top_textbox();
                  for (int i = 0; i < std::ssize(enemy_locs) + std::ssize(player_locs); ++i) {
                     const auto arrow_obj = gba::obj{start_enemy_arrow_obj + i};
                     arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
                  }

                  auto&& [user, skill, target] = *info;
                  (void)target;
                  if (user.cur_mp >= skill.mp_cost) {
                     speed = user.stats.speed * skill.speed_multiplier();
                     user.cur_mp -= skill.mp_cost;

                     if (handle_skill_usage(*info) == should_reset::yes) {
                        return battle_result::soft_reset;
                     }
                  }
                  else {
                     speed = user.stats.speed;
                     if (display_insufficient_mp(keypad) == should_reset::yes) {
                        return battle_result::soft_reset;
                     }
                  }
               }

               if (std::ranges::fold_left(current_data.player_stats, 0, add_hp) == 0) {
                  display_top_text_in_box(u8"Defeated...");
                  if (wait_for_a_press(keypad) == should_reset::yes) {
                     return battle_result::soft_reset;
                  }
                  return battle_result::lose;
               }
               else if (std::ranges::fold_left(enemies, 0, add_hp) == 0) {
                  goto won;
               }
            }
         }
      }
   }

won:
   static constexpr auto valid_enemy
      = [](const auto index) noexcept { return index != static_cast<std::uint16_t>(enemy_indexes::no_enemy); };
   const std::uint32_t exp_total = std::ranges::fold_left(
      battle_enemies | std::views::filter(valid_enemy)
         | std::views::transform([](auto i) noexcept { return enemy_information[i].exp; }),
      0u,
      std::plus<>{});

   const std::uint32_t gold_total = std::ranges::fold_left(
      battle_enemies | std::views::filter(valid_enemy)
         | std::views::transform([](auto i) noexcept { return enemy_information[i].gold; }),
      0u,
      std::plus<>{});

   // Max potential EXP/gold per enemy is 65535
   // times that by 8 for 524280 so we need 6 characters

   const std::uint32_t totals[]{exp_total, gold_total};
   // TODO: Maybe center this text...?
   static constexpr const char8_t* earn_names[]{u8"EXP", u8"gold"};
   for (const auto& [amount, name] : std::views::zip(totals, earn_names)) {
      draw_text_box(text_screen_base, 0, 0, screen_tile_width, 3);
      write_at(text_screen_base, u8"Obtained", 1, 1);

      std::array<char8_t, 6> text_buffer;
      write_num_to_buffer(amount, text_buffer, '\0');
      write_at_n(text_screen_base, text_buffer.data(), text_buffer.size(), 10, 1);

      const auto text_len
         = std::ranges::distance(text_buffer | std::views::drop_while([](const auto c) { return c == '\0'; }));

      write_at(text_screen_base, name, 11 + text_len, 1);

      if (wait_for_a_press(keypad) == should_reset::yes) {
         return battle_result::soft_reset;
      }
   }

   // current_data.money = std::add_sat(current_data.money, gold_total);
   const auto old_gold = current_data.money;
   current_data.money += gold_total;
   if (current_data.money < old_gold) {
      current_data.money = std::numeric_limits<decltype(current_data.money)>::max();
   }
   for (auto& player_exp : current_data.player_exp) {
      const auto old_exp = player_exp;
      player_exp += exp_total;
      if (player_exp < old_exp) {
         player_exp = std::numeric_limits<std::remove_cvref_t<decltype(player_exp)>>::max();
      }
   }

   return battle_result::win;
}
