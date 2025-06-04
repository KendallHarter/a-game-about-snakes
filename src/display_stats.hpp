#ifndef DISPLAY_STATS_HPP
#define DISPLAY_STATS_HPP

#include "common.hpp"
#include "common_classes.hpp"
#include "gba.hpp"

#include <span>

should_reset show_stat_screen(
   gba::keypad_status& keypad,
   gba::bg_opt::screen_base_block loc,
   const combatant& c,
   std::span<const char8_t> name) noexcept;

#endif // DISPLAY_STATS_HPP
