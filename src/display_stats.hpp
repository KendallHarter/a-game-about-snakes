#ifndef DISPLAY_STATS_HPP
#define DISPLAY_STATS_HPP

#include "common.hpp"
#include "common_classes.hpp"
#include "gba.hpp"

#include <span>

enum struct is_enemy {
   yes,
   no
};

should_reset show_stat_screen(
   gba::keypad_status& keypad,
   gba::bg_opt::screen_base_block loc,
   const combatant& c,
   std::span<const char8_t> name,
   std::span<const char8_t> description,
   is_enemy enemy,
   gba::obj display_obj,
   const std::uint32_t* graphics,
   std::uint16_t sprite_tile) noexcept;

#endif // DISPLAY_STATS_HPP
