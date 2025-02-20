#include "font.hpp"

#include <array>
#include <cstdint>
#include <ranges>

namespace {

// temporary data for testing
constexpr std::uint8_t base_char_data[]{
   // 0
   0b0000'0000,
   0b1110'0000,
   0b1010'0000,
   0b1010'0000,
   0b1010'0000,
   0b1010'0000,
   0b1110'0000,
   0b0000'0000,
   // 1
   0b0000'0000,
   0b1000'0000,
   0b1000'0000,
   0b1000'0000,
   0b1000'0000,
   0b1000'0000,
   0b1000'0000,
   0b0000'0000,
};

constexpr std::array char_data = []() {
   std::array<std::uint32_t, sizeof(base_char_data)> to_ret{{}};
   for (const auto&& [i, c] : std::views::enumerate(base_char_data)) {
      for (auto shift = 0; shift != 8; ++shift) {
         to_ret[i] <<= 4;
         if (c & (1 << shift)) {
            to_ret[i] |= 0b0000'0001;
         }
      }
   }
   return to_ret;
}();

write_text_result write_char(std::uint32_t* loc, unsigned shift_amount, char8_t to_write) noexcept
{
   // Tile is 8x8
   // Each pixel is 4 bits
   // The bit width of each tile is then 32 bits = 4 bytes
   // Each tile is then 4 * 8 = 32 bytes

   // TODO: Create and load graphic & offset data from real data
   const std::uint32_t* const data = to_write == u8'0' ? &char_data[0] : &char_data[8];
   const unsigned width = to_write == u8'0' ? 4 : 2;
   const auto new_shift = shift_amount + width;
   for (std::size_t i = 0; i < 8; ++i) {
      loc[i] |= data[i] << (4 * shift_amount);
      if (new_shift > 8) {
         loc[i + 8] |= data[i] >> (4 * (new_shift - 8));
      }
   }
   return {new_shift % 8, new_shift >= 8 ? loc + 8 : loc};
}

} // end anonymous namespace

write_text_result write_text(std::uint32_t* loc, unsigned x, std::span<const char8_t> to_write) noexcept
{
   for (const auto& c : to_write) {
      const auto& [new_x, new_loc] = write_char(loc, x, c);
      x = new_x;
      loc = new_loc;
   }
   return {x, loc};
}
