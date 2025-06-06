#include "display_stats.hpp"

#include <utility>
#include <ranges>

should_reset show_stat_screen(
   gba::keypad_status& keypad,
   gba::bg_opt::screen_base_block loc,
   const combatant& c,
   std::span<const char8_t> name) noexcept
{
   static constexpr std::pair<const char8_t*, std::uint16_t base_stats::*> stat_info[]{
      {u8"HP", &base_stats::max_hp},
      {u8"MP", &base_stats::max_mp},
      {u8"Attack", &base_stats::attack},
      {u8"Defense", &base_stats::defense},
      {u8"M. Attack", &base_stats::m_attack},
      {u8"M. Defense", &base_stats::m_defense},
      {u8"Accuracy", &base_stats::accuracy},
      {u8"Evade", &base_stats::evasion},
      {u8"Speed", &base_stats::speed}};
   draw_text_box(loc, 0, 0, screen_tile_width, 3);
   // TODO:This is literally copy/pasted from battle.cpp; maybe refactor to have them both
   //      to be the same function?
   draw_text_box(loc, 0, 0, screen_tile_width, 3);
   const auto x_loc = screen_tile_width / 2 - name.size() / 2;
   write_at(loc, name, x_loc, 1);
   // Draw stats and stat names
   draw_text_box(loc, 0, 3, screen_tile_width, 12);
   for (const auto [i, stat_range] : std::views::enumerate(stat_info | std::views::chunk(2))) {
      for (const auto [offset, stat_info] : std::views::enumerate(stat_range)) {
         write_at(loc, stat_info.first, 1 + 14 * offset, 4 + i * 2);
         if (stat_info.second == &base_stats::max_hp || stat_info.second == &base_stats::max_mp) {
            // special case for HP/MP
            const auto cur_stat_ptr = stat_info.second == &base_stats::max_hp ? &combatant::cur_hp : &combatant::cur_mp;
            static constexpr auto slash_off = buffer_size_for_unsigned_num<std::uint16_t>;
            std::array<char8_t, buffer_size_for_unsigned_num<std::uint16_t> * 2 + 1> buf;
            write_num_to_buffer(c.*cur_stat_ptr, {buf.data(), buf.data() + slash_off}, ' ');
            buf[slash_off] = u8'/';
            write_num_to_buffer(c.stats.*(stat_info.second), {&buf[slash_off + 1], buf.end()}, ' ');
            write_at(loc, buf, 1 + offset * 14, 5 + i * 2);
         }
         else {
            // ordinary stat
            buffer_for_unsigned_num<std::uint16_t> buf;
            write_num_to_buffer(c.stats.*(stat_info.second), buf, ' ');
            write_at(loc, buf, 7 + offset * 14, 5 + i * 2);
         }
      }
   }
   while (true) {
      keypad.update();
      if (keypad.b_pressed()) {
         clear_screen(loc);
         return should_reset::no;
      }
      else if (keypad.soft_reset_buttons_held()) {
         return should_reset::yes;
      }
   }
}
