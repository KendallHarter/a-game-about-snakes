#ifndef SAVE_DATA_HPP
#define SAVE_DATA_HPP

#include "animation.hpp"
#include "common_classes.hpp"
#include "constants.hpp"
#include "map_and_events.hpp"
#include "static_vector.hpp"

#include "generated/events.hpp"

#include <array>
#include <cstring>
#include <ranges>
#include <type_traits>

inline constexpr std::array<char, 5> file_exists_string{'S', 'n', 'a', 'k', 'e'};

struct global_save_data {};

struct walker_save_data {
   std::uint16_t x;
   std::uint16_t y;
   const obj_animation_frame* cur_animation;
   const walker_event* base_event;
};

struct save_data {
   std::array<char, 5> exists_text;
   events::flags_t event_flags;
   std::underlying_type_t<events::map_names> map_index;
   std::uint8_t num_walkers;
   std::uint8_t event_layer_no;
   std::array<walker_save_data, max_num_walkers - 1> walker_data;
   std::uint16_t player_x;
   std::uint16_t player_y;
   const obj_animation_frame* player_animation;
   std::array<combatant, 4> player_stats = starting_player_stats;

   // Things still needed: event layer, map data
   void save_map_data(
      std::uint8_t event_layer_num,
      const map_engine::walker& player,
      const static_vector<map_engine::walker*, max_num_walkers>& walkers) noexcept
   {
      event_layer_no = event_layer_num;
      player_x = player.x;
      player_y = player.y;
      player_animation = player.handler.current_animation();
      num_walkers = static_cast<decltype(num_walkers)>(walkers.size() - 1);
      int copy_dest = 0;
      for (auto&& copy_from : walkers) {
         if (copy_from == &player) {
            continue;
         }
         auto& copy_to = walker_data[copy_dest];
         copy_dest += 1;
         copy_to.x = copy_from->x;
         copy_to.y = copy_from->y;
         copy_to.cur_animation = copy_from->handler.current_animation();
         copy_to.base_event = copy_from->base;
      }
   }

   void set_to_zero() noexcept
   {
      // clang-format off
      // This is _normally_ bad, but we know this is standard layout so just setting it to zero should be fine
      #pragma GCC diagnostic push
      #pragma GCC diagnostic ignored "-Wclass-memaccess"
      std::memset(this, 0, sizeof(save_data));
      #pragma GCC diagnostic pop
      // clang-format on
   }

   void mark_as_existing() noexcept { exists_text = file_exists_string; }

   bool exists() const noexcept { return exists_text == file_exists_string; }
};

static_assert(std::is_standard_layout_v<global_save_data>);
static_assert(std::is_standard_layout_v<save_data>);

// Make sure we have enough SRAM to save everything
static_assert(sizeof(global_save_data) + sizeof(save_data) * 4 <= 0x8000);

#endif // SAVE_DATA_HPP
