#ifndef SAVE_DATA_HPP
#define SAVE_DATA_HPP

#include "animation.hpp"
#include "common_classes.hpp"
#include "constants.hpp"
#include "static_vector.hpp"

#include "generated/events.hpp"

#include <array>
#include <cstring>
#include <ranges>
#include <type_traits>

inline constexpr std::array<char, 5> file_exists_string{'S', 'n', 'a', 'k', 'e'};

struct global_save_data {};

struct save_data {
   std::array<char, 5> exists_text;
   events::flags_t event_flags;
   std::uint16_t camera_x;
   std::uint16_t camera_y;
   std::uint8_t num_walkers;
   std::underlying_type_t<events::map_names> map_index;
   std::array<walker_event, max_num_walkers - 1> walker_data;

   constexpr void save_walkers(const static_vector<walker_event, max_num_walkers - 1>& walkers) noexcept
   {
      num_walkers = walker_data.size();
      std::ranges::copy(walkers, walker_data.begin());
   }

   void set_to_zero() noexcept
   {
// This is _normally_ bad, but we know this is standard layout so just setting it to zero should be fine
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wclass-memaccess"
      std::memset(this, 0, sizeof(save_data));
#pragma GCC diagnostic pop
   }

   constexpr void mark_as_existing() noexcept { exists_text = file_exists_string; }

   constexpr bool exists() const noexcept { return exists_text == file_exists_string; }
};

static_assert(std::is_standard_layout_v<global_save_data>);
static_assert(std::is_standard_layout_v<save_data>);

// Make sure we have enough SRAM to save everything
static_assert(sizeof(global_save_data) + sizeof(save_data) * 4 <= 0x8000);

#endif // SAVE_DATA_HPP
