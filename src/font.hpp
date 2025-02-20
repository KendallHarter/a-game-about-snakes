#ifndef FONT_HPP
#define FONT_HPP

#include <cstdint>
#include <span>

/// @brief Return result from write_text
struct write_text_result {
   unsigned shift_amount;
   std::uint32_t* loc;
};

/// @brief Writes variable width text to the specified location.
///
/// Uses a non-UTF8 text encoding and newlines are not supported.
///
/// @param loc The memory address to write to
/// @param x The x-location; must be 0 <= x < 8
/// @param to_write The text to write
/// @returns The shift amount and location the next character would be written to
write_text_result write_text(std::uint32_t* loc, unsigned x, std::span<const char8_t> to_write) noexcept;

inline write_text_result write_text(volatile std::uint32_t* loc, unsigned x, std::span<const char8_t> to_write) noexcept
{
   return write_text(const_cast<std::uint32_t*>(loc), x, to_write);
}

#endif // FONT_HPP
