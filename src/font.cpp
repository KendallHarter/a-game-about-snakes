#include "font.hpp"

#include "generated/font_width.hpp"
#include "generated/variable_width_font.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <ranges>

namespace {

write_text_result write_char(std::uint32_t* loc, unsigned shift_amount, char8_t to_write) noexcept
{
   // Tile is 8x8
   // Each pixel is 4 bits
   // The bit width of each tile is then 32 bits = 4 bytes
   // Each tile is then 4 * 8 = 32 bytes

   const std::uint32_t* const data = &bg_pal0::variable_width_font[to_write * 8];
   const unsigned width = font_widths[to_write];
   const auto new_shift = shift_amount + width;
   for (std::size_t i = 0; i < 8; ++i) {
      loc[i] |= data[i] << (4 * shift_amount);
      if (new_shift > 8) {
         loc[i + 8] |= data[i] >> (4 * (width - (new_shift - 8)));
      }
   }
   return {new_shift % 8, new_shift >= 8 ? loc + 8 : loc};
}

} // end anonymous namespace

write_text_result write_text(std::uint32_t* loc, unsigned x, std::span<const char8_t> to_write) noexcept
{
   for (const auto& c : to_write) {
      if (c == u8'0') {
         for (int i = 0; i < 26; ++i) {
            const auto& [new_x, new_loc] = write_char(loc, x, static_cast<char8_t>(i));
            x = new_x;
            loc = new_loc;
         }
      }
      else {
         for (int i = 0; i < 26; ++i) {
            const auto& [new_x, new_loc] = write_char(loc, x, static_cast<char8_t>(i + 32));
            x = new_x;
            loc = new_loc;
         }
      }
   }
   return {x, loc};
}
