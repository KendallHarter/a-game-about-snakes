#ifndef SAVE_DATA_HPP
#define SAVE_DATA_HPP

#include "animation.hpp"
#include "bitset.hpp"
#include "common_classes.hpp"
#include "constants.hpp"
#include "learn_lists.hpp"
#include "map_and_events.hpp"
#include "sram.hpp"
#include "static_vector.hpp"

#include "generated/events.hpp"
#include "generated/skills.hpp"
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

   bool exists() const noexcept { return exists_text == file_exists_string; }
};

struct save_data {
   static inline constexpr std::array<std::int8_t, 4> default_target_cursor_memory{{-1, -1, -1, -1}};
   static inline constexpr std::array<std::int8_t, 4> default_cursor_memory{{0, 0, 0, 0}};

   constexpr save_data() noexcept
   {
      std::ranges::fill(skill_target_cursor_memory, default_target_cursor_memory);
      std::ranges::fill(magic_target_cursor_memory, default_target_cursor_memory);
      std::ranges::fill(item_target_cursor_memory, default_target_cursor_memory);
   }

   std::array<char, 4> exists_text{};
   std::uint64_t frame_count{};
   std::array<std::array<char8_t, max_name_len>, 4> player_names{};
   std::uint32_t money{};
   events::flags_t event_flags{};
   events::map_names map_index{};
   std::uint8_t num_walkers{};
   std::uint8_t event_layer_no{};
   std::array<walker_save_data, max_num_walkers - 1> walker_data{};
   std::uint16_t player_x{};
   std::uint16_t player_y{};
   direction player_dir{};
   std::array<combatant, 4> player_stats{};
   std::array<std::array<skill_indexes, max_skills_per_char>, 4> player_skills{};
   std::array<std::array<skill_indexes, max_skills_per_char>, 4> player_magic{};
   std::array<std::uint32_t, 4> player_exp{};
   // Items, Skills, and Magic
   std::array<std::int8_t, std::size(item_skills)> items_bought{{0, 0, 0, 0}};
   std::array<std::int8_t, std::size(item_skills)> items_owned{{0, 0, 0, 0}};
   std::array<bitset<std::size(skill_skills)>, 4> skills_learned{};
   std::array<bitset<std::size(magic_skills)>, 4> magic_learned{};
   // Memory cursors for battles
   std::array<std::int8_t, 4> battle_memory_cursor = default_cursor_memory;
   std::array<std::int8_t, 4> attack_memory_cursor = default_target_cursor_memory;
   std::array<std::array<std::int8_t, max_skills_per_char>, 4> skill_target_cursor_memory{};
   std::array<std::array<std::int8_t, max_skills_per_char>, 4> magic_target_cursor_memory{};
   std::array<std::array<std::int8_t, number_of_items>, 4> item_target_cursor_memory{};
   std::array<std::int8_t, 4> skill_cursor_memory = default_cursor_memory;
   std::array<std::int8_t, 4> magic_cursor_memory = default_cursor_memory;
   std::array<std::int8_t, 4> item_cursor_memory = default_cursor_memory;

   void save_map_data(
      std::uint8_t event_layer_num,
      const map_engine::walker& player,
      const static_vector<map_engine::walker*, max_num_walkers>& walkers) noexcept;

   void reset() noexcept;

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
