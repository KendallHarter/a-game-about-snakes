#ifndef SAVE_DATA_HPP
#define SAVE_DATA_HPP

#include "animation.hpp"
#include "common_classes.hpp"
#include "constants.hpp"
#include "map_and_events.hpp"
#include "sram.hpp"
#include "static_vector.hpp"

#include "generated/events.hpp"
#include "generated/walk.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <ranges>
#include <type_traits>

inline constexpr std::array<char, 4> file_exists_string{'S', 'n', 'e', 'k'};

struct global_save_data {
   std::int8_t last_save_data;
};

struct walker_save_data {
   std::uint16_t x;
   std::uint16_t y;
   std::uint16_t event_index;
   direction cur_direction;
};

struct save_data_header {
   std::array<char, 4> exists_text;
   std::uint64_t frame_count;
   std::array<char8_t, max_name_len> player_one_name;

   inline bool exists() const noexcept { return exists_text == file_exists_string; }
};

struct save_data {
   std::array<char, 4> exists_text;
   std::uint64_t frame_count;
   std::array<std::array<char8_t, max_name_len>, 4> player_names;
   std::uint32_t money;
   events::flags_t event_flags;
   events::map_names map_index;
   std::uint8_t num_walkers;
   std::uint8_t event_layer_no;
   std::array<walker_save_data, max_num_walkers - 1> walker_data;
   std::uint16_t player_x;
   std::uint16_t player_y;
   direction player_dir;
   std::array<combatant, 4> player_stats;

   void save_map_data(
      std::uint8_t event_layer_num,
      const map_engine::walker& player,
      const static_vector<map_engine::walker*, max_num_walkers>& walkers) noexcept
   {
      static constexpr auto anim_to_dir = [](const obj_animation_frame* anim) {
         if (anim == animations::walk_up || anim == animations::walk_up_idle) {
            return direction::up;
         }
         else if (anim == animations::walk_down || anim == animations::walk_down_idle) {
            return direction::down;
         }
         else if (anim == animations::walk_left || anim == animations::walk_left_idle) {
            return direction::left;
         }
         else if (anim == animations::walk_right || anim == animations::walk_right_idle) {
            return direction::right;
         }
         std::unreachable();
      };
      event_layer_no = event_layer_num;
      player_x = player.x;
      player_y = player.y;
      player_dir = anim_to_dir(player.handler.current_animation());
      num_walkers = static_cast<decltype(num_walkers)>(walkers.size() - 1);
      int copy_dest = 0;
      for (const auto& copy_from : walkers) {
         if (copy_from == &player) {
            continue;
         }
         auto& copy_to = walker_data[copy_dest];
         copy_dest += 1;
         copy_to.x = copy_from->x;
         copy_to.y = copy_from->y;
         copy_to.cur_direction = anim_to_dir(copy_from->handler.current_animation());
         copy_to.event_index = copy_from->event_index;
      }
   }

   void set_to_zero() noexcept
   {
      // clang-format off
      // This is _normally_ bad, but we know this is standard layout so just setting it to zero should be fine
      #pragma GCC diagnostic push
      #pragma GCC diagnostic ignored "-Wclass-memaccess"
      std::memset(this, 0, sizeof(*this));
      #pragma GCC diagnostic pop
      // clang-format on
   }

   void mark_as_existing() noexcept { exists_text = file_exists_string; }

   bool exists() const noexcept { return exists_text == file_exists_string; }
};

static_assert(std::is_standard_layout_v<save_data_header>);
static_assert(std::is_standard_layout_v<global_save_data>);
static_assert(std::is_standard_layout_v<save_data>);

// Have to manually do this since there's no reflection yet
static_assert(offsetof(save_data_header, exists_text) == offsetof(save_data, exists_text));
static_assert(offsetof(save_data_header, frame_count) == offsetof(save_data, frame_count));
static_assert(offsetof(save_data_header, player_one_name) == offsetof(save_data, player_names));

save_data_header load_file_header(int file_no) noexcept;
global_save_data load_global_data() noexcept;
void save_to_file(const save_data& to_save, int file_no) noexcept;
save_data load_save_file(int file_no) noexcept;

// Make sure we have enough SRAM to save everything
static_assert(sizeof(global_save_data) + sizeof(save_data) * num_files <= 0x8000);

#endif // SAVE_DATA_HPP
