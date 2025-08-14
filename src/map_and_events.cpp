#include "map_and_events.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/events.hpp"
#include "generated/font_mapping.hpp"
#include "generated/game_won.hpp"
#include "generated/game_won_palette.hpp"
#include "generated/learn_skills.hpp"
#include "generated/maps_by_index.hpp"
#include "generated/obj_pal0.hpp"
#include "generated/obj_pal1.hpp"
#include "generated/obj_pal2.hpp"
#include "generated/obj_pal3.hpp"
#include "generated/obj_pal4.hpp"
#include "generated/obj_pal5.hpp"
#include "generated/obj_pal6.hpp"
#include "generated/set_skills.hpp"
#include "generated/skills.hpp"
#include "generated/snake_walk.hpp"
#include "generated/test_tileset.hpp"
#include "generated/walk.hpp"

#include "battle.hpp"
#include "common.hpp"
#include "font.hpp"
#include "globals.hpp"
#include "learn_lists.hpp"
#include "save_data.hpp"

#include <algorithm>
#include <ranges>
#include <utility>
#include <variant>

namespace map_engine {

namespace {

constexpr auto text_screen_base = gba::bg_opt::screen_base_block::b58;
constexpr auto low_priority_screen_base = gba::bg_opt::screen_base_block::b60;
constexpr auto high_priority_screen_base = gba::bg_opt::screen_base_block::b62;
constexpr auto high_priority_text_screen_base = gba::bg_opt::screen_base_block::b56;

constexpr auto text_bg = gba::bg0;
constexpr auto low_priority_bg = gba::bg1;
constexpr auto high_priority_bg = gba::bg2;
constexpr auto high_priority_text_bg = gba::bg3;

constexpr auto text_x = 1;
constexpr auto text_y = 16;

// This is used in place of a walker event for the main character
constexpr walker_event dummy_walker_event{0, 0, 0, 0, 0, false, obj_pal0::snake_walk, animations::walk_down_idle};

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

enum struct [[nodiscard]] should_soft_reset {
   yes,
   no
};

constexpr auto height_per_char = screen_tile_height / 4;
constexpr auto base_x_loc = screen_tile_width - 16;

void draw_hp_mp(const combatant& stats, int y_loc) noexcept
{
   std::array<char8_t, 5> buffer;
   const std::uint16_t cur_hpmp[]{stats.cur_hp, stats.cur_mp};
   const std::uint16_t max_hpmp[]{stats.stats.max_hp, stats.stats.max_mp};
   for (const auto& [i, cur_stat, max_stat] : std::views::zip(std::views::iota(0), cur_hpmp, max_hpmp)) {
      // write_num_to_buffer(cur_stat, buffer, ' ');
      // write_at_n(text_screen_base, buffer.data(), buffer.size(), base_x_loc + 4, y_loc + i);
      write_num_to_buffer(max_stat, buffer, ' ');
      write_at_n(text_screen_base, buffer.data(), buffer.size(), base_x_loc + 9, y_loc + i);
   }
}

void draw_char_status() noexcept
{
   for (int i = 0; i < 4; ++i) {
      const auto base_y_loc = i * height_per_char;
      draw_text_box(text_screen_base, base_x_loc, base_y_loc, screen_tile_width - base_x_loc, height_per_char);
      write_at_n(
         text_screen_base,
         current_data.player_names[i].data(),
         current_data.player_names[i].size(),
         base_x_loc + 2,
         base_y_loc + 1);
      const auto& stats = current_data.player_stats[i];
      write_at(text_screen_base, u8"MP:", base_x_loc + 6, base_y_loc + 3);
      write_at(text_screen_base, u8"HP:", base_x_loc + 6, base_y_loc + 2);
      draw_hp_mp(stats, base_y_loc + 2);
   }
}

should_soft_reset stat_change_menu(gba::keypad_status& keypad, int player_choice) noexcept
{
   int stat_choice = 0;
   // Three tuple of: stat name, stat pointer, base stat EXP cost
   static constexpr std::tuple<const char8_t*, std::uint16_t base_stats::*, std::uint8_t> stat_info[]{
      {u8"Max HP", &base_stats::max_hp, 3},
      {u8"Max MP", &base_stats::max_mp, 3},
      {u8"Attack", &base_stats::attack, 5},
      {u8"Defense", &base_stats::defense, 5},
      {u8"M. Attack", &base_stats::m_attack, 5},
      {u8"M. Defense", &base_stats::m_defense, 5},
      {u8"Accuracy", &base_stats::accuracy, 2},
      {u8"Evade", &base_stats::evasion, 5},
      {u8"Speed", &base_stats::speed, 50}};
   static constexpr auto calc_skill_cost
      = [](const int change, const int base_amount, const int base_cost) noexcept -> unsigned {
      const auto cost = static_cast<unsigned>(base_cost + base_cost * (change / base_amount));
      return std::ranges::min(cost, 99999u);
   };
   static constexpr int max_choice = std::ssize(stat_info) - 1;
   auto& cur_stats = current_data.player_stats[player_choice];
   auto& cur_exp = current_data.player_exp[player_choice];

   draw_text_box(text_screen_base, 0, 0, 15, screen_tile_height);
   write_at(text_screen_base, arrow_with_background, 1, 1 + stat_choice * 2);
   for (const auto& [i, stat_name] : std::views::enumerate(std::views::elements<0>(stat_info))) {
      write_at(text_screen_base, stat_name, 2, 1 + i * 2);
   }
   draw_text_box(high_priority_text_screen_base, 8, 0, 7, 6);

   write_at(high_priority_text_screen_base, u8"EXP", 9, 1);
   write_at(high_priority_text_screen_base, u8"Cost", 9, 3);

   const auto draw_stats_change_screen = [&]() {
      for (const auto& [i, stat_ptr] : std::views::enumerate(std::views::elements<1>(stat_info))) {
         std::array<char8_t, 5> stat_buffer;
         write_num_to_buffer(cur_stats.stats.*stat_ptr, stat_buffer, ' ');
         write_at_n(text_screen_base, stat_buffer.data(), stat_buffer.size(), 3, 2 + i * 2);
      }
      std::array<char8_t, 5> exp_buffer;
      write_num_to_buffer(cur_exp > max_display_exp ? max_display_exp : cur_exp, exp_buffer, ' ');
      write_at_n(high_priority_text_screen_base, exp_buffer.data(), exp_buffer.size(), 9, 2);
      const auto stat_ptr = std::get<1>(stat_info[stat_choice]);
      const auto base_cost = std::get<2>(stat_info[stat_choice]);
      const auto cur_stat = current_data.player_stats[player_choice].stats.*stat_ptr;
      const auto base_stat = starting_player_stats[player_choice].stats.*stat_ptr;
      const auto cur_cost = calc_skill_cost(cur_stat - base_stat, base_stat, base_cost);
      write_num_to_buffer(cur_cost, exp_buffer, ' ');
      write_at_n(high_priority_text_screen_base, exp_buffer.data(), exp_buffer.size(), 9, 4);
   };

   // Stat selection
   // Make the repeat keys more globally available?
   static constexpr auto initial_countdown_base = 15;
   static constexpr auto after_countdown_base = 4;
   int initial_countdown = initial_countdown_base;
   int after_countdown = after_countdown_base;
   while (true) {
      draw_stats_change_screen();
      wait_one_frame();
      keypad.update();

      const auto old_choice = stat_choice;

      if (keypad.b_pressed()) {
         return should_soft_reset::no;
      }
      else if (keypad.soft_reset_buttons_held()) {
         return should_soft_reset::yes;
      }
      if (keypad.up_pressed()) {
         stat_choice -= 1;
      }
      else if (keypad.down_pressed()) {
         stat_choice += 1;
      }
      if (stat_choice < 0) {
         stat_choice = max_choice;
      }
      else if (stat_choice > max_choice) {
         stat_choice = 0;
      }

      if (keypad.left_held() || keypad.right_held()) {
         if (initial_countdown > 0) {
            initial_countdown -= 1;
         }
         else {
            if (after_countdown == 0) {
               after_countdown = after_countdown_base;
            }
            else {
               after_countdown -= 1;
            }
         }
      }
      else {
         initial_countdown = initial_countdown_base;
         after_countdown = after_countdown_base;
      }

      if (old_choice != stat_choice) {
         write_at(text_screen_base, u8' ', 1, 1 + old_choice * 2);
         write_at(text_screen_base, arrow_with_background, 1, 1 + stat_choice * 2);
      }

      const auto stat_ptr = std::get<1>(stat_info[stat_choice]);
      const auto base_cost = std::get<2>(stat_info[stat_choice]);
      const auto cur_stat = current_data.player_stats[player_choice].stats.*stat_ptr;
      const auto base_stat = starting_player_stats[player_choice].stats.*stat_ptr;
      const auto stat_cost = calc_skill_cost(cur_stat - base_stat, base_stat, base_cost);
      if (
         (keypad.left_held() && keypad.r_held()) || keypad.left_pressed()
         || (keypad.left_held() && after_countdown == 0)) {
         const auto min_stat = player_base_stats.*stat_ptr;
         auto& cur_stat = cur_stats.stats.*stat_ptr;
         if (cur_stat > min_stat) {
            current_data.player_exp[player_choice] += calc_skill_cost(cur_stat - base_stat - 1, base_stat, base_cost);
            cur_stats.stats.*stat_ptr -= 1;
            cur_stats.cur_hp = cur_stats.stats.max_hp;
            cur_stats.cur_mp = cur_stats.stats.max_mp;
            // if (cur_stats.cur_hp > cur_stats.stats.max_hp) {
            //    cur_stats.cur_hp = cur_stats.stats.max_hp;
            // }
            // if (cur_stats.cur_mp > cur_stats.stats.max_mp) {
            //    cur_stats.cur_mp = cur_stats.stats.max_mp;
            // }
            draw_hp_mp(cur_stats, player_choice * height_per_char + 2);
         }
      }
      else if (
         (keypad.right_held() && keypad.r_held()) || keypad.right_pressed()
         || (keypad.right_held() && after_countdown == 0)) {
         if (
            current_data.player_exp[player_choice] >= static_cast<unsigned>(stat_cost)
            && cur_stats.stats.*stat_ptr != max_stats.*stat_ptr) {
            cur_stats.stats.*stat_ptr += 1;
            current_data.player_exp[player_choice] -= stat_cost;
            draw_hp_mp(cur_stats, player_choice * height_per_char + 2);
         }
      }
   }
}

// The callback takes the minimum viewable option on the screen and then the selection on the screen
// It is called each time the cursor changes position
using update_display_callback = void (*)(std::int8_t, std::int8_t) noexcept;

// This is... really not that great but I guess it works
// Returns the relative position and not the aboslute (should probably change that/rewrite this...)
std::pair<int, int> do_scrolling_menu(
   gba::keypad_status& keypad,
   int x,
   int y,
   std::int8_t* selection_memory,
   std::int8_t max_selection,
   int page_size,
   update_display_callback update_display) noexcept
{
   std::int8_t default_selection = 0;
   if (!selection_memory) {
      selection_memory = &default_selection;
   }
   auto& selection = *selection_memory;
   std::int8_t min_on_screen = *selection_memory;
   update_display(min_on_screen, *selection_memory);
   write_at(text_screen_base, arrow_with_background, x, y);
   keypad.update();
   while (true) {
      keypad.update();
      if (keypad.a_pressed()) {
         return {selection - min_on_screen, selection};
      }
      else if (keypad.b_pressed()) {
         return {menu_choice::b_pressed, -1};
      }
      else if (keypad.soft_reset_buttons_held()) {
         return {menu_choice::soft_reset_pressed, -1};
      }

      const auto start_sel = selection;
      if (keypad.down_pressed()) {
         selection += 1;
      }
      else if (keypad.up_pressed()) {
         selection -= 1;
      }
      // TODO: Handle page scrolling with L/R
      selection = std::clamp(selection, std::int8_t{0}, max_selection);
      if (start_sel != selection) {
         // erase old arrow
         write_at(text_screen_base, u8' ', x, y + start_sel - min_on_screen);
         if (selection >= min_on_screen + page_size) {
            // scroll down
            min_on_screen += 1;
         }
         else if (selection < min_on_screen) {
            // scroll up
            min_on_screen -= 1;
         }
         // draw new arrow
         write_at(text_screen_base, arrow_with_background, x, y + selection - min_on_screen);
         update_display(min_on_screen, selection);
      }
   }
}

// TODO: Remove the templated-ness of this?
template<std::size_t N>
should_soft_reset set_skills(
   gba::keypad_status& keypad,
   int player_choice,
   std::array<std::array<skill_indexes, max_skills_per_char>, 4>& skill_list,
   const bitset<N>& learned_skills,
   std::span<const skill_indexes> learn_set) noexcept
{
   std::int8_t first_choice_memory = 0;
   std::int8_t scrolling_menu_memory = 0;
   while (true) {
      // do within the loop to clear out old arrows
      copy_screen(screens::set_skills, text_screen_base);
      for (const auto&& [i, index] : std::views::enumerate(skill_list[player_choice])) {
         const char8_t* const name = [&]() {
            if (index == skill_indexes::attack) {
               return u8"(none)";
            }
            return skills[std::to_underlying(index)].name;
         }();
         write_at(text_screen_base, name, 2, 1 + i);
      }
      // unfortunate statics but whatareyagonnado
      constinit static std::array<std::array<skill_indexes, max_skills_per_char>, 4>* static_skill_list = nullptr;
      constinit static int static_player_choice = 0;
      constinit static bitset<N> static_known_skills{};
      constinit static std::span<const skill_indexes> static_learn_set{};
      static_skill_list = &skill_list;
      static_player_choice = player_choice;
      static_known_skills = learned_skills;
      static_learn_set = learn_set;
      const auto skill_slot = do_selection(
         text_screen_base, 1, 1, menu_back_out::allowed, 4, &first_choice_memory, 1, [](std::int8_t selection) {
            const auto index = (*static_skill_list)[static_player_choice][selection];
            if (index != skill_indexes::attack) {
               write_skill_mults(text_screen_base, 7, 13, index);
            }
            else {
               // Clear out old skill mults
               for (int y = 0; y < 5; ++y) {
                  write_at(text_screen_base, u8"       ", 7, 13 + y);
               }
               write_at(text_screen_base, u8"      ", 8, 13 + 5);
            }
            return should_exit::no;
         });
      if (skill_slot == menu_choice::b_pressed) {
         return should_soft_reset::no;
      }
      else if (skill_slot == menu_choice::soft_reset_pressed) {
         return should_soft_reset::yes;
      }
      else {
         const auto num_skills_known = learned_skills.count();
         if (num_skills_known > 0) {
            // more static :/
            constinit static static_vector<skill_indexes, 4> skills_in_menu;
            constinit static std::size_t static_num_skills_known{};
            static_num_skills_known = num_skills_known;
            const auto [res, absolute] = do_scrolling_menu(
               keypad,
               1,
               7,
               &scrolling_menu_memory,
               num_skills_known - 1,
               4,
               [](std::int8_t lowest_selection, std::int8_t cur_selection) noexcept {
                  // Find the first 4 learned skills (is there a better way to do this???)
                  // Probably just generate a static_array with all the skills once rather than do this each time...
                  skills_in_menu.clear();
                  for (std::size_t i = lowest_selection; i < N; ++i) {
                     if (static_known_skills.is_set(i)) {
                        skills_in_menu.push_back(static_learn_set[i]);
                        if (skills_in_menu.size() == skills_in_menu.max_size()) {
                           break;
                        }
                     }
                  }
                  // Clear old skill names
                  for (int y = 0; y < static_cast<int>(skills_in_menu.max_size()); ++y) {
                     for (int x = 0; x < screen_tile_width - 3; ++x) {
                        write_at(text_screen_base, u8' ', 2 + x, 7 + y);
                     }
                  }
                  // Write skill names
                  for (int y = 0; y < std::ssize(skills_in_menu); ++y) {
                     write_at(text_screen_base, skills[std::to_underlying(skills_in_menu[y])].name, 2, 7 + y);
                  }
                  // Clear up/down arrows (don't use write_at because it truncates to char8_t)
                  gba::bg_screen_loc16(text_screen_base)[14 + 6 * 32] = message_box::top_middle;
                  gba::bg_screen_loc16(text_screen_base)[14 + 11 * 32] = message_box::bottom_middle;
                  // Write up/down arrows, if appropriate
                  if (lowest_selection > 0) {
                     gba::bg_screen_loc16(text_screen_base)[14 + 6 * 32]
                        = gba::make_tile(u8'`', 0, gba::obj_opt::vflip::enable, gba::obj_opt::hflip::disable);
                  }
                  if (lowest_selection + 4 < static_cast<int>(static_num_skills_known)) {
                     gba::bg_screen_loc16(text_screen_base)[14 + 11 * 32] = u8'`';
                  }
                  // Clear out old skill mults
                  for (int y = 0; y < 5; ++y) {
                     write_at(text_screen_base, u8"       ", 22, 13 + y);
                  }
                  write_at(text_screen_base, u8"      ", 23, 13 + 5);
                  write_skill_mults(text_screen_base, 22, 13, skills_in_menu[cur_selection - lowest_selection]);
               });
            (void)absolute;
            if (res == menu_choice::b_pressed) {
               // do nothing
            }
            else if (res == menu_choice::soft_reset_pressed) {
               return should_soft_reset::yes;
            }
            else {
               // assign the skill to the slot
               skill_list[player_choice][skill_slot] = skills_in_menu[res];
            }
         }
      }
   }
}

// TODO: Remove the templated-ness of this?
template<std::size_t N>
should_soft_reset learn_skills(
   gba::keypad_status& keypad,
   int player_choice,
   bitset<N>& learned_skills,
   std::array<std::array<skill_indexes, max_skills_per_char>, 4>& skill_list,
   std::span<const skill_indexes> learn_set) noexcept
{
   std::int8_t scrolling_menu_memory = 0;
   while (true) {
      copy_screen(screens::learn_skills, text_screen_base);
      // I'm REALLY not liking all this static... maybe consider turning do_scrolling_menu into taking a function object
      // instead of pointer?
      constinit static bitset<N>* static_learned_skills_ptr{};
      constinit static std::span<const skill_indexes> static_learn_set{};
      constinit static int static_player_choice{};
      static static_vector<skill_indexes, 7> skills_in_menu{};
      static_learned_skills_ptr = &learned_skills;
      static_learn_set = learn_set;
      static_player_choice = player_choice;
      const auto [res, absolute] = do_scrolling_menu(
         keypad,
         1,
         4,
         &scrolling_menu_memory,
         N - 1,
         static_cast<std::size_t>(skills_in_menu.max_size()),
         [](std::int8_t lowest_selection, std::int8_t cur_selection) noexcept {
            skills_in_menu.clear();
            for (std::size_t i = lowest_selection; i < N; ++i) {
               skills_in_menu.push_back(static_learn_set[i]);
               if (skills_in_menu.size() == skills_in_menu.max_size()) {
                  break;
               }
            }
            // Clear old skill names
            for (int y = 0; y < static_cast<int>(skills_in_menu.max_size()); ++y) {
               for (int x = 0; x < screen_tile_width - 3; ++x) {
                  write_at(text_screen_base, u8' ', 2 + x, 4 + y);
               }
            }
            // Write skill names
            for (int y = 0; y < std::ssize(skills_in_menu); ++y) {
               write_at(text_screen_base, u8"                          ", 2, 4 + y);
               if (static_learned_skills_ptr->is_set(lowest_selection + y)) {
                  write_at(text_screen_base, u8'*', 2, 4 + y);
               }
               write_at(text_screen_base, skills[std::to_underlying(skills_in_menu[y])].name, 3, 4 + y);
            }
            // Write skill description
            draw_text_box(text_screen_base, 0, 0, screen_tile_width, 3);
            const auto skill_desc
               = skills[std::to_underlying(skills_in_menu[cur_selection - lowest_selection])].description;
            if (skill_desc) {
               write_at(text_screen_base, skill_desc, 1, 1);
            }
            // Write skill info for current skill
            for (int y = 0; y < 5; ++y) {
               write_at(text_screen_base, u8"       ", 7, 13 + y);
            }
            write_at(text_screen_base, u8"      ", 8, 13 + 5);
            write_skill_mults(text_screen_base, 7, 13, skills_in_menu[cur_selection - lowest_selection]);
            // Write secondary info
            for (int y = 0; y < 6; ++y) {
               write_at(text_screen_base, u8"     ", 24, 13 + y);
            }
            write_at(text_screen_base, u8"      ", 16, 14);
            write_skill_secondary(text_screen_base, 25, 13, skills_in_menu[cur_selection - lowest_selection]);
            // Experience
            buffer_for_unsigned_num<std::remove_reference_t<decltype(current_data.player_exp[0])>> exp_buf;
            write_num_to_buffer(current_data.player_exp[static_player_choice], exp_buf, u8' ');
            write_at(text_screen_base, exp_buf, 19, 17);
            // Clear up/down arrows (don't use write_at because it truncates to char8_t)
            gba::bg_screen_loc16(text_screen_base)[14 + 3 * 32] = message_box::top_middle;
            gba::bg_screen_loc16(text_screen_base)[14 + 11 * 32] = message_box::bottom_middle;
            // Write up/down arrows, if appropriate
            if (lowest_selection > 0) {
               gba::bg_screen_loc16(text_screen_base)[14 + 3 * 32]
                  = gba::make_tile(u8'`', 0, gba::obj_opt::vflip::enable, gba::obj_opt::hflip::disable);
            }
            if (lowest_selection + std::ssize(skills_in_menu) < static_cast<int>(N)) {
               gba::bg_screen_loc16(text_screen_base)[14 + 11 * 32] = u8'`';
            }
         });
      if (res == menu_choice::b_pressed) {
         return should_soft_reset::no;
      }
      else if (res == menu_choice::soft_reset_pressed) {
         return should_soft_reset::yes;
      }
      else {
         // learn the skill if possible
         const auto& to_learn = skills[std::to_underlying(skills_in_menu[res])];
         if (learned_skills.is_clear(absolute) && to_learn.exp_cost <= current_data.player_exp[player_choice]) {
            current_data.player_exp[player_choice] -= to_learn.exp_cost;
            learned_skills.set(absolute);
            // Set the skill if there's a free spot
            for (auto&& spot : skill_list[player_choice]) {
               if (spot == skill_indexes::attack) {
                  spot = skills_in_menu[res];
                  break;
               }
            }
         }
      }
   }
}

using character_menu_func = should_soft_reset (*)(gba::keypad_status&, int) noexcept;
should_soft_reset do_character_menu(
   gba::keypad_status& keypad, std::int8_t* cursor_memory, character_menu_func after_selection) noexcept
{
   while (true) {
      clear_screen(text_screen_base);
      clear_screen(high_priority_text_screen_base);
      draw_char_status();
      const auto player_choice
         = do_selection(text_screen_base, base_x_loc + 1, 1, menu_back_out::allowed, 4, cursor_memory, height_per_char);
      if (player_choice == menu_choice::b_pressed) {
         return should_soft_reset::no;
      }
      else if (player_choice == menu_choice::soft_reset_pressed) {
         return should_soft_reset::yes;
      }
      else if (after_selection(keypad, player_choice) == should_soft_reset::yes) {
         return should_soft_reset::yes;
      }
   }
}

} // end anonymous namespace

void walker::step(
   const gba::obj obj,
   const camera cam,
   const map_data& map,
   const static_vector<walker*, max_num_walkers>& walkers,
   move_walkers should_move) noexcept
{
   if (should_move == move_walkers::yes) {
      const auto start_x_change = x_change;
      const auto start_y_change = y_change;
      if (x_change != 0 || y_change != 0) {
         // Check for tile collision
         const auto is_collision = [&](int x, int y) { return map.is_collision_tile(x / 8, (y + 8) / 8); };
         const auto fix_loc_from_change = [](int loc, int change) noexcept {
            return change > 0 ? (loc + change) / 8 * 8 : (loc + change + 7) / 8 * 8;
         };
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
         // check diagonal
         if (x_change != 0 && y_change != 0) {
            const bool x_change_sign = x_change > 0;
            const bool y_change_sign = y_change > 0;
            if (
               is_collision(x + x_change, y + y_change)
               || is_collision(x + x_change + 7 * x_change_sign, y + y_change + 7 * y_change_sign)) {
               x = fix_loc_from_change(x, x_change);
               y = fix_loc_from_change(y, y_change);
               x_change = 0;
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
         static constexpr std::array<std::pair<const obj_animation_frame*, const obj_animation_frame*>, 4> idle_mapping{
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
   }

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
   init_font();
   // disable_screen();
   // Copy palettes in (probably should redo this as a loop...)
   gba::dma3_copy(std::begin(obj_pal0::palette), std::end(obj_pal0::palette), gba::obj_palette_addr32(0));
   gba::dma3_copy(std::begin(obj_pal1::palette), std::end(obj_pal1::palette), gba::obj_palette_addr32(1));
   gba::dma3_copy(std::begin(obj_pal2::palette), std::end(obj_pal2::palette), gba::obj_palette_addr32(2));
   gba::dma3_copy(std::begin(obj_pal3::palette), std::end(obj_pal3::palette), gba::obj_palette_addr32(3));
   gba::dma3_copy(std::begin(obj_pal4::palette), std::end(obj_pal4::palette), gba::obj_palette_addr32(4));
   gba::dma3_copy(std::begin(obj_pal5::palette), std::end(obj_pal5::palette), gba::obj_palette_addr32(5));
   gba::dma3_copy(std::begin(obj_pal6::palette), std::end(obj_pal6::palette), gba::obj_palette_addr32(6));
   // Copy map tiles in
   gba::dma3_copy(std::begin(bg_pal0::test_tileset), std::end(bg_pal0::test_tileset), gba::bg_char_tile_loc32(128));
   {
      using namespace gba::bg_opt;
      text_bg.set_options(gba::bg_options{}.set(screen_size::text_256x256).set(text_screen_base).set(priority::p1));
      low_priority_bg.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(low_priority_screen_base).set(priority::p3));
      high_priority_bg.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(high_priority_screen_base).set(priority::p2));
      high_priority_text_bg.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(high_priority_text_screen_base).set(priority::p0));
   }
   clear_screen(text_screen_base);
   clear_screen(high_priority_text_screen_base);
   disable_all_sprites();
   // Make sure scroll locations haven't been messed with
   low_priority_bg.set_scroll(0, 0);
   high_priority_bg.set_scroll(0, 0);
   text_bg.set_scroll(0, 0);
}

run_map_result run_map(const map_load_option& opt) noexcept
{
   static constexpr auto event_is_active = [&](const event_data& cur_event) noexcept {
      return cur_event.deactivate_flag_index == 0xFFFF
          || current_data.event_flags.is_clear(cur_event.deactivate_flag_index);
   };
   const auto dir_to_anim = [](direction dir) {
      switch (dir) {
      case direction::up: return animations::walk_up_idle;
      case direction::down: return animations::walk_down_idle;
      case direction::left: return animations::walk_left_idle;
      case direction::right: return animations::walk_right_idle;
      }
      std::unreachable();
   };
   const auto&& [player_x, player_y, map_index, event_layer_no, player_anim] = [&]() {
      if (std::holds_alternative<load_map>(opt)) {
         return *std::get_if<load_map>(&opt);
      }
      else {
         const auto& [load_from] = *std::get_if<load_from_save>(&opt);
         return load_map{
            load_from->player_x,
            load_from->player_y,
            events::map_names{load_from->map_index},
            load_from->event_layer_no,
            dir_to_anim(load_from->player_dir)};
      }
   }();
   const auto& map = maps::by_index[std::to_underlying(map_index)];
   walker player{
      player_x,
      player_y,
      // use a dummy index; it should never be used
      0xFFFF,
      &dummy_walker_event,
      obj_animation_handler{
         gba::obj{0}, 0, player_anim ? player_anim : animations::walk_down_idle, obj_pal0::snake_walk}};
   static_vector<walker, max_num_walkers - 1> event_walkers;
   static_vector<walker*, max_num_walkers> walker_pointers;

   if (std::holds_alternative<load_from_save>(opt)) {
      const auto& [load_from] = *std::get_if<load_from_save>(&opt);
      for (const auto& [i, load_walker] :
           std::views::enumerate(std::views::take(load_from->walker_data, load_from->num_walkers))) {
         const auto& event = map.event_layers[load_from->event_layer_no].walker_events[load_walker.event_index];
         event_walkers.push_back(
            walker{
               load_walker.x,
               load_walker.y,
               load_walker.event_index,
               &event,
               obj_animation_handler{
                  gba::obj{1 + i},
                  static_cast<std::uint16_t>(2 + 2 * i),
                  dir_to_anim(load_walker.cur_direction),
                  event.graphics}});
      }
   }
   else {
      for (const auto& [i, event] : std::views::enumerate(map.event_layers[event_layer_no].walker_events)) {
         if (event_is_active(events::data[event.event_index])) {
            event_walkers.push_back(
               walker{
                  event.x,
                  event.y,
                  i,
                  &event,
                  obj_animation_handler{
                     gba::obj{1 + i}, static_cast<std::uint16_t>(2 + 2 * i), event.default_anim, event.graphics}});
         }
      }
   }

   walker_pointers.push_back(&player);
   for (auto& walk : event_walkers) {
      walker_pointers.push_back(&walk);
   }

   const auto do_save = [&](save_data& save_to) noexcept {
      save_to = current_data;
      save_to.mark_as_existing();
      save_to.save_map_data(event_layer_no, player, walker_pointers);
      save_to.map_index = map_index;
   };

   const auto save_backup = [&]() noexcept { do_save(backup_data); };

   const auto sort_walkers_by_y
      = [&]() noexcept { std::ranges::sort(walker_pointers, std::greater<>{}, [](const auto& w) { return w->y; }); };
   const auto init_sprites = [&]() noexcept {
      for (const auto& [i, walk] : std::views::enumerate(walker_pointers)) {
         (void)walk;
         const auto obj = gba::obj{i};
         obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable).set(gba::obj_opt::shape::vertical));
         obj.set_attr1(gba::obj_attr1_options{}.set(gba::obj_opt::size::v8x16));
         obj.set_attr2(gba::obj_attr2_options{}.set(gba::obj_opt::priority::p3));
      }
   };
   init_sprites();

   camera cam{0, 0};
   const auto center_camera_on = [&](const walker& walk) noexcept {
      low_priority_bg.set_scroll(cam.x, cam.y);
      high_priority_bg.set_scroll(cam.x, cam.y);
      cam.x = walk.x + 4 - screen_width / 2;
      cam.y = walk.y + 8 - screen_height / 2;
   };

   // Update all the events to start so they appear properly
   center_camera_on(player);
   const auto step_walkers = [&](move_walkers should_move) noexcept {
      sort_walkers_by_y();
      for (auto&& [i, walk] : std::views::enumerate(walker_pointers)) {
         walk->step(gba::obj{i}, cam, map, walker_pointers, should_move);
      }
   };
   step_walkers(move_walkers::no);

   // Draw both layers and scroll them
   const auto reset_screen = [&]() noexcept {
      draw_layer_tiles(cam, low_priority_screen_base, map.low_priority_tiles, map.width);
      draw_layer_tiles(cam, high_priority_screen_base, map.high_priority_tiles, map.width);
      low_priority_bg.set_scroll(cam.x, cam.y);
      high_priority_bg.set_scroll(cam.x, cam.y);
   };
   reset_screen();

   // Enable the screen now
   const auto enable_screen = []() noexcept {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(
         gba::lcd_options{}
            .set(forced_blank::off)
            .set(display_bg0::on)
            .set(display_bg1::on)
            .set(display_bg2::on)
            .set(display_bg3::on)
            .set(bg_mode::mode_0)
            .set(display_obj::on)
            .set(obj_char_mapping::one_dimensional));
   };
   enable_screen();

   const auto update_screen = [&]() noexcept {
      const auto start_x = cam.x;
      const auto start_y = cam.y;
      center_camera_on(player);
      scroll_layer_tiles(
         cam, cam.x - start_x, cam.y - start_y, low_priority_screen_base, map.low_priority_tiles, map.width);
      scroll_layer_tiles(
         cam, cam.x - start_x, cam.y - start_y, high_priority_screen_base, map.high_priority_tiles, map.width);
   };

   gba::keypad_status keypad;
   keypad.update();
   keypad.update();

   // Structs to be part of the variant for what can happen
   struct no_event_occured {};
   struct game_over {};
   struct change_map {
      events::map_names map_index;
      std::uint16_t x;
      std::uint16_t y;
      std::uint16_t event_layer;
   };
   struct standard_ending {};
   struct return_to_title {};
   using handle_event_result = std::variant<no_event_occured, game_over, change_map, standard_ending, return_to_title>;

   const auto handle_event = [&](std::span<const char8_t> event, walker* cur_walker) noexcept -> handle_event_result {
      const auto move_walker = [&](walker& to_move, int x_dest, int y_dest, int speed) {
         int* changes[]{&to_move.x_change, &to_move.y_change};
         const int* dests[]{&x_dest, &y_dest};
         const int* locs[]{&to_move.x, &to_move.y};
         bool need_to_wait_a_frame = true;
         while (to_move.x != x_dest || to_move.y != y_dest) {
            for (auto&& [dest, loc, change] : std::views::zip(dests, locs, changes)) {
               if (*loc > *dest) {
                  *change = -speed;
                  if (*change + *loc < *dest) {
                     *change = *dest - *loc;
                  }
               }
               else if (*loc < *dest) {
                  *change = speed;
                  if (*change + *loc > *dest) {
                     *change = *dest - *loc;
                  }
               }
               else {
                  *change = 0;
               }
            }
            step_walkers(move_walkers::yes);
            update_screen();
            if (to_move.x == x_dest && to_move.y == y_dest) {
               break;
            }
            // Do this at the end so the facing direction is correct
            keypad.update();
            if (keypad.r_held() || keypad.soft_reset_buttons_held()) {
               need_to_wait_a_frame = false;
               to_move.x = x_dest;
               to_move.y = y_dest;
               break;
            }
            else {
               need_to_wait_a_frame = false;
               wait_one_frame();
            }
         }
         for (const auto& change : changes) {
            *change = 0;
         }
         if (need_to_wait_a_frame) {
            step_walkers(move_walkers::yes);
            update_screen();
            wait_one_frame();
         }
      };

      static constexpr auto display_varwidth_text = [](std::array<std::span<const char8_t>, 3> text) noexcept {
         // Clear out yes/no prompt and anything else potentially there (256 / 8 tiles, 15 lines, 16-bits per tile)
         std::ranges::fill_n(gba::bg_screen_loc32(text_screen_base), ((256 / 8) * 15) / 2, 0);
         const auto start_bg_tile = gba::bg_screen_loc16(high_priority_text_screen_base);
         draw_text_box(text_screen_base, 0, 15, 30, 5);
         // Clear out old text
         for (std::size_t i = 512; i < 512 + 32 * 3; ++i) {
            for (std::size_t j = 0; j < 8; ++j) {
               gba::bg_char_tile_loc32(i)[j] = 0;
            }
         }
         for (int y = 0; y < 3; ++y) {
            const auto base_loc = start_bg_tile + y * 32 + 32 * (screen_tile_height - 4) + 1;
            std::ranges::iota(base_loc, base_loc + 28, 512 + y * 30);
         }
         for (const auto&& [j, line] : std::views::enumerate(text)) {
            write_text(gba::bg_char_tile_loc32(512 + j * 30), 0, line);
         }
      };

      for (int i = 0; i < std::ssize(event); ++i) {
         switch (event[i]) {
         case events::null: break;

         case events::display_text: {
            const auto [l1_len, l2_len, l3_len] = events::get_args<events::display_text>(i, event);
            display_varwidth_text(
               {{{&event[i + 1], l1_len},
                 {&event[i + 1 + l1_len], l2_len},
                 {&event[i + 1 + l1_len + l2_len], l3_len}}});
            i += l1_len + l2_len + l3_len;
         } break;

         case events::erase_self: {
            using namespace gba::obj_opt;
            const auto loc = std::ranges::find(walker_pointers, cur_walker);
            // Disable the last sprite so it isn't duplicated
            const auto obj = gba::obj{std::ssize(walker_pointers) - 1};
            obj.set_attr0(gba::obj_attr0_options{}.set(display::disable));
            // Swap to back and remove instead of erase because order doesn't matter
            std::swap(walker_pointers.back(), *loc);
            walker_pointers.pop_back();
            step_walkers(move_walkers::no);
         } break;

         case events::move_player: {
            const auto [x_change, y_change, speed] = events::get_args<events::move_player>(i, event);
            const auto x_dest = player.x + x_change;
            const auto y_dest = player.y + y_change;
            move_walker(player, x_dest, y_dest, speed);
         } break;

         case events::move_self: {
            const auto [x_change, y_change, speed] = events::get_args<events::move_player>(i, event);
            const auto x_dest = cur_walker->x + x_change;
            const auto y_dest = cur_walker->y + y_change;
            move_walker(*cur_walker, x_dest, y_dest, speed);
         } break;

         case events::teleport_self: {
            const auto [x_change, y_change] = events::get_args<events::teleport_self>(i, event);
            cur_walker->x += x_change;
            cur_walker->y += y_change;
            step_walkers(move_walkers::yes);
         } break;

         case events::change_direction: {
            const auto [dir] = events::get_args<events::change_direction>(i, event);
            const auto loc = std::ranges::find(walker_pointers, cur_walker);
            const auto obj = gba::obj{2 * std::distance(walker_pointers.begin(), loc)};
            switch (dir) {
               using enum events::direction;
            case down: cur_walker->handler.change_animation(obj, animations::walk_down_idle); break;
            case up: cur_walker->handler.change_animation(obj, animations::walk_up_idle); break;
            case left: cur_walker->handler.change_animation(obj, animations::walk_left_idle); break;
            case right: cur_walker->handler.change_animation(obj, animations::walk_right_idle); break;
            }
            step_walkers(move_walkers::yes);
         } break;

         case events::set_flag: {
            const auto [flag_no] = events::get_args<events::set_flag>(i, event);
            current_data.event_flags.set(static_cast<std::size_t>(flag_no));
         } break;

         case events::unset_flag: {
            const auto [flag_no] = events::get_args<events::unset_flag>(i, event);
            current_data.event_flags.clear(static_cast<std::size_t>(flag_no));
         } break;

         case events::if_else_flag_set: {
            const auto [flag_no, offset] = events::get_args<events::if_else_flag_set>(i, event);
            if (!current_data.event_flags.is_set(static_cast<std::size_t>(flag_no))) {
               i += offset;
            }
         } break;

         case events::jump: {
            const auto [offset] = events::get_args<events::jump>(i, event);
            i += offset;
         } break;

         case events::end_event: {
            i = std::ssize(event);
         } break;

         case events::clear_textbox: {
            clear_screen(text_screen_base);
            clear_screen(high_priority_text_screen_base);
         } break;

         case events::yes_no: {
            const auto [offset] = events::get_args<events::yes_no>(i, event);
            static constexpr auto start_x = 24;
            static constexpr auto start_y = 11;
            draw_text_box(text_screen_base, start_x, start_y, 6, 4);
            static constexpr auto yes_no_choices = std::to_array<const char8_t*>({u8"Yes", u8"No"});
            const auto selection = do_menu(
               text_screen_base, start_x + 1, start_y + 1, menu_back_out::allowed, std::span{yes_no_choices}, nullptr);
            if (selection == menu_choice::soft_reset_pressed) {
               return return_to_title{};
            }
            else if (selection == 1 || selection == menu_choice::b_pressed) {
               i += offset;
            }
            keypad.update();
         } break;

         case events::wait_for_a: {
            keypad.update();
            while (!keypad.a_pressed() && !keypad.r_held()) {
               if (keypad.soft_reset_buttons_held()) {
                  return return_to_title{};
               }
               keypad.update();
            }
         } break;

         case events::battle: {
            const auto [battle_no] = events::get_args<events::battle>(i, event);

            for (auto& p : current_data.player_stats) {
               p.cur_hp = p.stats.max_hp;
               p.cur_mp = p.stats.max_mp;
            }
            const auto result = do_battle(battle_no);
            switch (result) {
            case battle_result::win: break;
            case battle_result::lose: return game_over{};
            case battle_result::soft_reset: return return_to_title{};
            }

            clear_screen(text_screen_base);
            init();
            init_sprites();
            for (auto&& [i, walk] : std::views::enumerate(walker_pointers)) {
               walk->handler.refresh(gba::obj{i});
            }
            step_walkers(move_walkers::no);
            reset_screen();
            enable_screen();
         } break;

         case events::change_map: {
            const auto [map_no, x, y, event_layer] = events::get_args<events::change_map>(i, event);

            return change_map{map_no, x, y, event_layer};
         } break;

         case events::give_item: {
            const auto [item_index] = events::get_args<events::give_item>(i, event);

            // Get max item name length for setting up a buffer
            // This is kind of a pain but it's needed
            static constexpr auto item_names =
               []<std::size_t... I>(std::index_sequence<I...>) -> std::array<std::span<const char8_t>, sizeof...(I)>
            {
               static constexpr auto handle_single = []<std::size_t Index>() -> std::span<const char8_t> {
                  static constexpr auto name = skills[std::to_underlying(item_skills[Index])].name;
                  // dumb workaround thing
                  static constexpr auto array_name = []() {
                     std::array<char8_t, static_cast<std::size_t>(u8strlen(name))> to_ret;
                     std::ranges::copy_n(name, to_ret.size(), to_ret.begin());
                     return to_varwidth_font(to_ret);
                  }();
                  return {array_name};
               };

               return { handle_single.template operator()<I>()... };
            }
            (std::make_index_sequence<std::size(item_skills)>{});

            static constexpr auto max_item_len
               = std::ranges::max(item_names | std::views::transform([](const auto& name) { return name.size(); }));
            static constexpr auto max_item_pixel_len = std::ranges::max(
               item_names | std::views::transform([](const auto& name) { return varwidth_pixel_width(name); }));

            static constexpr auto start_obtain_message = to_varwidth_font(u8"Obtained a ");
            static constexpr auto end_obtain_message = to_varwidth_font(u8".");
            static constexpr auto start_full_message = to_varwidth_font(u8"Would have obtained a");
            static constexpr auto end_full_message = to_varwidth_font(u8",");
            static constexpr auto second_line_obtain_message = std::array<char8_t, 0>{{}};
            static constexpr auto second_line_full_message = to_varwidth_font(u8"but the inventory is full.");

            static constexpr std::span<const char8_t> start_messages[]{start_obtain_message, start_full_message};
            static constexpr std::span<const char8_t> end_messages[]{end_obtain_message, end_full_message};

            static constexpr auto longest_text_pixel_len = std::ranges::max(
               std::views::zip(start_messages, end_messages) | std::views::transform([](const auto& messages) {
                  return varwidth_pixel_width(std::get<0>(messages)) + varwidth_pixel_width(std::get<1>(messages));
               }));

            static_assert(longest_text_pixel_len + max_item_pixel_len <= screen_width);

            static constexpr auto max_start_message_size
               = std::ranges::max_element(start_messages, {}, [](const auto& s) { return s.size(); })->size();
            static constexpr auto max_end_message_size
               = std::ranges::max_element(end_messages, {}, [](const auto& s) { return s.size(); })->size();

            static constexpr auto buffer_size = max_start_message_size + max_item_len + max_end_message_size;

            std::array<char8_t, buffer_size> buffer;

            const auto write_to_buffer
               = [&](std::span<const char8_t> start_msg, std::span<const char8_t> end_msg) -> std::span<const char8_t> {
               const auto write_item_loc = std::ranges::copy(start_msg, buffer.begin());
               const auto write_end_loc
                  = std::ranges::copy(item_names[std::to_underlying(item_index)], write_item_loc.out);
               const auto end_loc = std::ranges::copy(end_msg, write_end_loc.out);
               return {buffer.begin(), end_loc.out};
            };

            const auto spans = [&]() -> std::pair<std::span<const char8_t>, std::span<const char8_t>> {
               if (current_data.items_owned[std::to_underlying(item_index)] != max_item_limit) {
                  current_data.items_owned[std::to_underlying(item_index)] += 1;
                  return {write_to_buffer(start_obtain_message, end_obtain_message), second_line_obtain_message};
               }
               else {
                  return {write_to_buffer(start_full_message, end_full_message), second_line_full_message};
               }
            }();

            display_varwidth_text({{spans.first, spans.second, {}}});
            keypad.update();
            while (!keypad.a_pressed() && !keypad.r_held()) {
               if (keypad.soft_reset_buttons_held()) {
                  return return_to_title{};
               }
               keypad.update();
            }
         } break;

         case events::win_game: {
            display_256_color_bitmap(bitmap_game_won, palette_game_won);
            keypad.update();
            while (!keypad.a_pressed()) {
               if (keypad.soft_reset_buttons_held()) {
                  return return_to_title{};
               }
               keypad.update();
            }
            init();
            init_sprites();
            for (auto&& [i, walk] : std::views::enumerate(walker_pointers)) {
               walk->handler.refresh(gba::obj{i});
            }
            step_walkers(move_walkers::no);
            reset_screen();
            enable_screen();
         } break;

         case events::teleport_player: {
            const auto [x_change, y_change] = events::get_args<events::teleport_player>(i, event);
            player.x += x_change;
            player.y += y_change;
            step_walkers(move_walkers::no);
         } break;
         }
      }
      // End of event; clear the text box
      clear_screen(text_screen_base);
      clear_screen(high_priority_text_screen_base);
      return standard_ending{};
   };

   // Run init events (only when not loading from files)
   if (std::holds_alternative<load_map>(opt)) {
      for (auto& walk : event_walkers) {
         // We ignore what happens in here (for now?)
         const auto& event = events::data[walk.base->init_event_index];
         if (event_is_active(event)) {
            (void)handle_event(events::data[walk.base->init_event_index].data, &walk);
         }
      }
   }

   // Save data on entry to new maps (TODO: Is this a good idea?)
   if (std::holds_alternative<load_map>(opt)) {
      save_backup();
   }

   std::int8_t start_menu_default_choice = 0;
   std::int8_t char_cursor_memory = 0;

   int previous_x = player.x;
   int previous_y = player.y;

   while (true) {
      wait_one_frame();

      keypad.update();

      if (keypad.soft_reset_buttons_held()) {
         return result_return_to_title{};
      }

      if (keypad.start_pressed()) {
         while (true) {
            static constexpr auto options = std::to_array<const char8_t*>(
               {u8"Stats", u8"Set Skills", u8"Set Magic", u8"Learn Skills", u8"Learn Magic", u8"Shop", u8"Save"});
            static constexpr auto stats_opt = 0;
            static constexpr auto set_skills_opt = 1;
            static constexpr auto set_magic_opt = 2;
            static constexpr auto learn_skills_opt = 3;
            static constexpr auto learn_magic_opt = 4;
            static constexpr auto shop_opt = 5;
            static constexpr auto save_opt = 6;
            static constexpr auto max_len = std::ranges::max(options | std::views::transform(u8strlen));
            // Draw money
            static constexpr auto money_start_x = 1;
            static constexpr auto money_start_y = screen_tile_height - 2;
            buffer_for_unsigned_num<decltype(current_data.money)> money_buffer;
            draw_text_box(text_screen_base, money_start_x - 1, money_start_y - 1, money_buffer.size() + 3, 3);
            write_num_to_buffer(current_data.money, money_buffer, ' ');
            write_at_n(text_screen_base, money_buffer.data(), money_buffer.size(), money_start_x, money_start_y);
            write_at(text_screen_base, u8'G', money_start_x + money_buffer.size(), money_start_y);
            draw_text_box(text_screen_base, screen_tile_width - max_len - 3, 0, max_len + 3, options.size() + 2);
            // Draw item counts
            draw_text_box(text_screen_base, screen_tile_width - 17, 14, 17, 6);
            display_items(text_screen_base, screen_tile_width - 17 + 1, 15, current_data.items_owned);
            const auto choice = do_menu(
               text_screen_base,
               screen_tile_width - max_len - 2,
               1,
               menu_back_out::allowed,
               options,
               &start_menu_default_choice);

            // Handle this outside the switch so we can break out of the loop
            if (choice == menu_choice::b_pressed) {
               break;
            }

            switch (choice) {
            case menu_choice::soft_reset_pressed: {
               return result_return_to_title{};
            } break;

            case stats_opt: {
               if (do_character_menu(keypad, &char_cursor_memory, stat_change_menu) == should_soft_reset::yes) {
                  return result_return_to_title{};
               }
            } break;

            case set_skills_opt: {
               if (
                  do_character_menu(
                     keypad,
                     &char_cursor_memory,
                     [](gba::keypad_status& k, int i) noexcept {
                        return set_skills(
                           k, i, current_data.player_skills, current_data.skills_learned[i], skill_skills);
                     })
                  == should_soft_reset::yes) {
                  return result_return_to_title{};
               }
            } break;

            case set_magic_opt: {
               if (
                  do_character_menu(
                     keypad,
                     &char_cursor_memory,
                     [](gba::keypad_status& k, int i) noexcept {
                        return set_skills(k, i, current_data.player_magic, current_data.magic_learned[i], magic_skills);
                     })
                  == should_soft_reset::yes) {
                  return result_return_to_title{};
               }
            } break;

            case learn_skills_opt: {
               if (
                  do_character_menu(
                     keypad,
                     &char_cursor_memory,
                     [](gba::keypad_status& k, int i) noexcept {
                        return learn_skills(
                           k, i, current_data.skills_learned[i], current_data.player_skills, skill_skills);
                     })
                  == should_soft_reset::yes) {
                  return result_return_to_title{};
               }
            } break;

            case learn_magic_opt: {
               if (
                  do_character_menu(
                     keypad,
                     &char_cursor_memory,
                     [](gba::keypad_status& k, int i) noexcept {
                        return learn_skills(
                           k, i, current_data.magic_learned[i], current_data.player_magic, magic_skills);
                     })
                  == should_soft_reset::yes) {
                  return result_return_to_title{};
               }
            } break;

            case shop_opt: {
               static constexpr auto shop_money_x = 1;
               static constexpr auto shop_money_y = screen_tile_height - 8;
               static constexpr auto start_menu_y = shop_money_y + 3;
               static constexpr auto start_cost = shop_money_x + money_buffer.size() + 3;
               draw_text_box(high_priority_text_screen_base, shop_money_x - 1, shop_money_y + 2, screen_tile_width, 6);

               const auto draw_item_counts = [&]() {
                  display_items(high_priority_text_screen_base, 2, 15, current_data.items_owned);
                  // draw items bought in square brackets
                  for (const auto& [i, skill] :
                       std::views::enumerate(item_skills | std::views::transform([](const auto& v) {
                                                return skills[static_cast<std::size_t>(v)];
                                             }))) {
                     // only need two characters for the numbers since the max is 99
                     std::array<char8_t, 4> count_buf{u8'[', u8' ', u8' ', u8']'};
                     write_num_to_buffer(
                        current_data.items_bought[i], {count_buf.data() + 1, count_buf.end() - 1}, ' ');
                     write_at_n(
                        high_priority_text_screen_base, count_buf.data(), count_buf.size(), 18, start_menu_y + i);
                  }
               };

               const auto update_money = [&]() {
                  buffer_for_unsigned_num<decltype(current_data.money)> money_buffer;
                  draw_text_box(
                     high_priority_text_screen_base, shop_money_x - 1, shop_money_y - 1, money_buffer.size() + 3, 3);
                  write_at(high_priority_text_screen_base, u8'G', shop_money_x + money_buffer.size(), shop_money_y);
                  write_num_to_buffer(current_data.money, money_buffer, ' ');
                  write_at_n(
                     high_priority_text_screen_base,
                     money_buffer.data(),
                     money_buffer.size(),
                     shop_money_x,
                     shop_money_y);
               };

               const auto update_cost = [&](int menu_choice) {
                  draw_text_box(
                     high_priority_text_screen_base, start_cost - 1, shop_money_y - 1, money_buffer.size() + 7, 3);
                  write_at(high_priority_text_screen_base, u8"Cost: ", start_cost, shop_money_y);
                  const auto cur_item = skills[static_cast<std::size_t>(item_skills[menu_choice])];
                  buffer_for_unsigned_num<decltype(cur_item.exp_cost)> cost_buffer;
                  write_num_to_buffer(cur_item.exp_cost, cost_buffer, ' ');
                  write_at_n(
                     high_priority_text_screen_base,
                     cost_buffer.data(),
                     cost_buffer.size(),
                     start_cost + 10,
                     shop_money_y);
               };

               keypad.update();
               auto menu_loc = 0;
               update_money();
               update_cost(menu_loc);
               draw_item_counts();
               write_at(high_priority_text_screen_base, u8'\x04', 1, start_menu_y + menu_loc);
               while (!keypad.b_pressed()) {
                  const auto old_loc = menu_loc;

                  keypad.update();
                  if (keypad.soft_reset_buttons_held()) {
                     return result_return_to_title{};
                  }
                  else if (keypad.up_pressed()) {
                     menu_loc -= 1;
                  }
                  else if (keypad.down_pressed()) {
                     menu_loc += 1;
                  }

                  menu_loc = std::clamp(menu_loc, 0, 3);
                  if (old_loc != menu_loc) {
                     write_at(high_priority_text_screen_base, u8' ', 1, start_menu_y + old_loc);
                     write_at(high_priority_text_screen_base, u8'\x04', 1, start_menu_y + menu_loc);
                     update_cost(menu_loc);
                  }

                  const auto base_cost = skills[static_cast<std::size_t>(item_skills[menu_loc])].exp_cost;

                  if (keypad.left_pressed() && current_data.items_bought[menu_loc] > 0) {
                     current_data.money += base_cost;
                     current_data.items_bought[menu_loc] -= 1;
                     current_data.items_owned[menu_loc] -= 1;
                     update_money();
                     draw_item_counts();
                     write_at(high_priority_text_screen_base, u8'\x04', 1, start_menu_y + menu_loc);
                  }
                  else if (
                     keypad.right_pressed() && current_data.items_owned[menu_loc] < 99
                     && current_data.money >= base_cost) {
                     current_data.money -= base_cost;
                     current_data.items_bought[menu_loc] += 1;
                     current_data.items_owned[menu_loc] += 1;
                     update_money();
                     draw_item_counts();
                     write_at(high_priority_text_screen_base, u8'\x04', 1, start_menu_y + menu_loc);
                  }
               }
               clear_screen(high_priority_text_screen_base);
            } break;

            case save_opt: {
               const auto save_choice = select_save_file(file_must_exist::no);
               if (save_choice == menu_choice::b_pressed) {
                  // Do nothing
               }
               else if (save_choice == menu_choice::soft_reset_pressed) {
                  return result_return_to_title{};
               }
               else {
                  do_save(current_data);
                  save_to_file(current_data, save_choice);
                  {
                     using namespace gba::bg_opt;
                     gba::bg0.set_options(
                        gba::bg_options{}.set(screen_size::text_256x256).set(text_screen_base).set(priority::p1));
                     gba::bg0.set_scroll(0, 0);
                     gba::bg1.set_options(
                        gba::bg_options{}
                           .set(screen_size::text_256x256)
                           .set(high_priority_text_screen_base)
                           .set(priority::p0));
                     gba::bg1.set_scroll(0, 0);
                  }
                  {
                     using namespace gba::lcd_opt;
                     gba::lcd.set_options(
                        gba::lcd_options{}
                           .set(display_bg0::on)
                           .set(display_bg1::on)
                           .set(bg_mode::mode_0)
                           .set(forced_blank::off));
                  }
                  clear_screen(high_priority_text_screen_base);
                  draw_text_box(
                     high_priority_text_screen_base, screen_tile_width / 2 - 4, screen_tile_height / 2 - 3, 8, 3);
                  write_at(
                     high_priority_text_screen_base, u8"Saved!", screen_tile_width / 2 - 3, screen_tile_height / 2 - 2);
                  keypad.update();
                  keypad.update();
                  while (!keypad.a_pressed()) {
                     keypad.update();
                  }
               }
               // disable_screen();
               init();
               init_sprites();
               for (auto&& [i, walk] : std::views::enumerate(walker_pointers)) {
                  walk->handler.refresh(gba::obj{i});
               }
               step_walkers(move_walkers::no);
               reset_screen();
               enable_screen();
            } break;
            }
            // Prevent spurious A presses from activating events after saving, etc.
            // This is maybe an indicator to just have a global keypad status
            keypad.update();
            clear_screen(text_screen_base);
         }
         keypad.update();
         clear_screen(text_screen_base);
      }
      else {
         // Movement of player character
         const auto reset_player_movement = [&]() {
            player.y_change = 0;
            player.x_change = 0;
         };

         handle_event_result event_result{no_event_occured{}};
         const auto event_occurred = [&]() noexcept { return !std::holds_alternative<no_event_occured>(event_result); };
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
                  const auto event_no = walk->base->event_index;
                  const auto cur_event = events::data[event_no];
                  if (event_is_active(cur_event)) {
                     reset_player_movement();
                     save_backup();
                     static constexpr std::pair<const obj_animation_frame*, const obj_animation_frame*>
                        anim_to_opposite[]{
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
                     step_walkers(move_walkers::yes);
                     update_screen();
                     event_result = handle_event(cur_event.data, walk);
                     break;
                  }
               }
            }

            // Interaction events
            if (!event_occurred()) {
               for (const auto& inter : map.event_layers[event_layer_no].interact_trigger_events) {
                  const auto& cur_event = events::data[inter.event_index];
                  if (event_is_active(cur_event)) {
                     if (collision(collide_box, {inter.x, inter.y, inter.width, inter.height})) {
                        reset_player_movement();
                        // Pass player as a dummy parameter to prevent warnings
                        save_backup();
                        event_result = handle_event(cur_event.data, &player);
                        break;
                     }
                  }
               }
            }

            // TODO: Treasure chests?
         }

         // Collide events
         if (!event_occurred()) {
            for (const auto& event : map.event_layers[event_layer_no].collide_trigger_events) {
               const auto& cur_event = events::data[event.event_index];
               if (event_is_active(cur_event)) {
                  if (collision({player.x, player.y + 8, 8, 8}, {event.x, event.y, event.width, event.height})) {
                     reset_player_movement();
                     // reset to previous location to prevent getting "locked" into events on reload
                     std::ranges::swap(previous_x, player.x);
                     std::ranges::swap(previous_y, player.y);
                     save_backup();
                     // swap back to the original values so the player doesn't teleport after the event ends
                     std::ranges::swap(previous_x, player.x);
                     std::ranges::swap(previous_y, player.y);
                     event_result = handle_event(cur_event.data, &player);
                     break;
                  }
               }
            }
         }

         previous_x = player.x;
         previous_y = player.y;

         // I want to use std::visit and an overload set, but direct returning is important
         // so that we don't end up stack overflowing
         if (std::holds_alternative<no_event_occured>(event_result)) {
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

            step_walkers(move_walkers::yes);
            update_screen();
         }
         else if (std::holds_alternative<game_over>(event_result)) {
            return result_game_over{};
         }
         else if (std::holds_alternative<standard_ending>(event_result)) {
            // do nothing
         }
         else if (std::holds_alternative<change_map>(event_result)) {
            const auto& [map_index, x, y, event_layer] = *std::get_if<change_map>(&event_result);
            clear_screen(text_screen_base);
            init();
            return load_map{x, y, map_index, event_layer, player.handler.current_animation()};
         }
         else if (std::holds_alternative<return_to_title>(event_result)) {
            return result_return_to_title{};
         }
      }
   }
}

} // end namespace map_engine
