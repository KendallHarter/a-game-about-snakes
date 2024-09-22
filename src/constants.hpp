#ifndef CONSTANTS_HPP
#define CONSTANTS_HPP

#include "common_classes.hpp"
#include "gba.hpp"

#include <array>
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
inline constexpr auto max_skills_per_char = 32;

inline constexpr auto max_exp = 99999;

inline constexpr auto max_stat = 9999;

// A buffer of large enough size to fit all unsigned numbers of the specified type
template<std::unsigned_integral T>
using buffer_for_unsigned_num
   = std::array<char8_t, static_cast<std::size_t>(std::ceil(std::log10(std::numeric_limits<T>::max())))>;

inline constexpr auto arrow_with_background = '\x04';
inline constexpr auto arrow_hollow_background = '\x05';
inline constexpr auto arrow_no_background = '\x06';
inline constexpr auto arrow_hollow_no_background = '\x07';
inline constexpr auto damage_numbers_start = '\x08';
inline constexpr auto healing_numbers_start = '\x12';
inline constexpr auto miss_graphics_start = '\x1C';
inline constexpr auto battle_graphics_length = (miss_graphics_start + 3) - damage_numbers_start;

namespace message_box {

inline constexpr auto top_left = '\x01';
inline constexpr auto top_middle = '\x02';
inline constexpr auto top_right
   = gba::make_tile(top_left, 0, gba::obj_opt::vflip::disable, gba::obj_opt::hflip::enable);
inline constexpr auto side_left = '\x03';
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

inline constexpr std::array<base_stats, 4> player_base_stats{{
   {.max_hp = 60,
    .max_mp = 10,
    .attack = 10,
    .defense = 10,
    .m_attack = 10,
    .m_defense = 10,
    .evasion = 10,
    .accuracy = 10,
    .speed = 10},
   {.max_hp = 60,
    .max_mp = 10,
    .attack = 10,
    .defense = 10,
    .m_attack = 10,
    .m_defense = 10,
    .evasion = 10,
    .accuracy = 10,
    .speed = 10},
   {.max_hp = 60,
    .max_mp = 10,
    .attack = 10,
    .defense = 10,
    .m_attack = 10,
    .m_defense = 10,
    .evasion = 10,
    .accuracy = 10,
    .speed = 10},
   {.max_hp = 60,
    .max_mp = 10,
    .attack = 10,
    .defense = 10,
    .m_attack = 10,
    .m_defense = 10,
    .evasion = 10,
    .accuracy = 10,
    .speed = 10},
}};

inline constexpr std::array<combatant, 4> starting_player_stats{
   {{.cur_hp = player_base_stats[0].max_hp, .cur_mp = player_base_stats[0].max_mp, .stats = player_base_stats[0]},
    {.cur_hp = player_base_stats[1].max_hp, .cur_mp = player_base_stats[0].max_mp, .stats = player_base_stats[1]},
    {.cur_hp = player_base_stats[2].max_hp, .cur_mp = player_base_stats[0].max_mp, .stats = player_base_stats[2]},
    {.cur_hp = player_base_stats[3].max_hp, .cur_mp = player_base_stats[0].max_mp, .stats = player_base_stats[3]}}};

#endif // CONSTANTS_HPP
