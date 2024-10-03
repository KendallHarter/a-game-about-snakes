#include "display_stats.hpp"

should_reset show_stat_screen(
   gba::keypad_status& keypad,
   gba::bg_opt::screen_base_block loc,
   const combatant& c,
   std::span<const char8_t> name,
   std::span<const char8_t> description,
   is_enemy enemy,
   gba::obj display_obj,
   const std::uint32_t* graphics,
   std::uint16_t sprite_tile) noexcept
{
   return should_reset::no;
}