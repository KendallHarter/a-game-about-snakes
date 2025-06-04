#ifndef CONSTANTS_HPP
#define CONSTANTS_HPP

#include "common_classes.hpp"
#include "gba.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <concepts>
#include <limits>

inline constexpr auto screen_width = 240;
inline constexpr auto screen_height = 160;
inline constexpr auto screen_tile_width = screen_width / 8;
inline constexpr auto screen_tile_height = screen_height / 8;

inline constexpr auto num_files = 4;

// The maximum length of a character name
inline constexpr auto max_name_len = 13;

// The maximum number of walker events on one map (this number includes the player character)
inline constexpr auto max_num_walkers = 32;

// The size of one tile in std::uint32_t units
inline constexpr auto tile_uint32_size = 8;

// Maximum number of skills/magic for each character
inline constexpr auto max_skills_per_char = 4;
inline constexpr auto number_of_items = 4;

// Max number of each item you can have
inline constexpr auto max_item_limit = 99;

inline constexpr auto max_display_exp = 99999;

inline constexpr base_stats max_stats{
   .max_hp = 65535,
   .max_mp = 65535,
   .attack = 9999,
   .defense = 9999,
   .m_attack = 9999,
   .m_defense = 9999,
   .accuracy = 9999,
   .evasion = 9999,
   .speed = 999};

// The minimum/maximum variance for starting speed values
using starting_speed_mult = unsigned_fixed_point<1, 7>;
inline constexpr starting_speed_mult min_starting_speed_mult{0.5};
inline constexpr starting_speed_mult max_starting_speed_mult{1.5};
inline constexpr unsigned speed_mod
   = 1 << std::bit_width(static_cast<unsigned>(max_stats.speed * speed_mult::max_value()));

// A buffer of large enough size to fit all unsigned numbers of the specified type
template<std::unsigned_integral T>
inline static constexpr auto buffer_size_for_unsigned_num
   = static_cast<std::size_t>(std::ceil(std::log10(std::numeric_limits<T>::max())));

template<std::unsigned_integral T>
using buffer_for_unsigned_num
   = std::array<char8_t, buffer_size_for_unsigned_num<T>>;

inline constexpr auto arrow_with_background = u8'\x04';
inline constexpr auto arrow_hollow_background = u8'\x05';
inline constexpr auto arrow_no_background = u8'\x06';
inline constexpr auto arrow_hollow_no_background = u8'\x07';
inline constexpr auto damage_numbers_start = u8'\x08';
inline constexpr auto healing_numbers_start = u8'\x12';
inline constexpr auto miss_graphics_start = u8'\x1C';
inline constexpr auto battle_graphics_length = (miss_graphics_start + 3) - damage_numbers_start;

namespace message_box {

inline constexpr auto top_left = u8'\x01';
inline constexpr auto top_middle = u8'\x02';
inline constexpr auto top_right
   = gba::make_tile(top_left, 0, gba::obj_opt::vflip::disable, gba::obj_opt::hflip::enable);
inline constexpr auto side_left = u8'\x03';
inline constexpr auto side_right
   = gba::make_tile(side_left, 0, gba::obj_opt::vflip::disable, gba::obj_opt::hflip::enable);
inline constexpr auto bottom_left
   = gba::make_tile(top_left, 0, gba::obj_opt::vflip::enable, gba::obj_opt::hflip::disable);
inline constexpr auto bottom_middle
   = gba::make_tile(top_middle, 0, gba::obj_opt::vflip::enable, gba::obj_opt::hflip::disable);
inline constexpr auto bottom_right
   = gba::make_tile(top_left, 0, gba::obj_opt::vflip::enable, gba::obj_opt::hflip::enable);

} // end namespace message_box

enum struct direction : std::int8_t {
   up,
   down,
   left,
   right
};

// The default minimum and maximum multipliers that a skill uses when not specified
inline constexpr damage_mult default_min_random_damage_mult{0.875};
inline constexpr damage_mult default_max_random_damage_mult{1.125};

inline constexpr base_stats player_base_stats{
   .max_hp = 30,
   .max_mp = 10,
   .attack = 10,
   .defense = 5,
   .m_attack = 10,
   .m_defense = 5,
   .accuracy = 10,
   .evasion = 10,
   .speed = 10};

inline constexpr std::array<combatant, 4> starting_player_stats{
   {{.cur_hp = player_base_stats.max_hp, .cur_mp = player_base_stats.max_mp, .stats = player_base_stats},
    {.cur_hp = player_base_stats.max_hp, .cur_mp = player_base_stats.max_mp, .stats = player_base_stats},
    {.cur_hp = player_base_stats.max_hp, .cur_mp = player_base_stats.max_mp, .stats = player_base_stats},
    {.cur_hp = player_base_stats.max_hp, .cur_mp = player_base_stats.max_mp, .stats = player_base_stats}}};

#endif // CONSTANTS_HPP
