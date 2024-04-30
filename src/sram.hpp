#ifndef SRAM_HPP
#define SRAM_HPP

#include <cstdint>
#include <type_traits>

template<typename T>
concept standard_layout = std::is_standard_layout_v<T>;

// SRAM can only be accessed with 8-bit reads/writes so we need specialized function for access
template<standard_layout T>
inline void sram_read(T& value, volatile std::uint8_t* loc) noexcept
{
   const auto ptr = reinterpret_cast<std::uint8_t*>(&value);
   for (int i = 0; i < static_cast<int>(sizeof(value)); ++i) {
      ptr[i] = loc[i];
   }
}

template<standard_layout T>
inline T sram_read(volatile std::uint8_t* loc) noexcept
{
   T read_into;
   sram_read(read_into, loc);
   return read_into;
}

template<standard_layout T>
inline void sram_write(const T& val, volatile std::uint8_t* loc) noexcept
{
   const auto ptr = reinterpret_cast<const std::uint8_t*>(&val);
   for (int i = 0; i < static_cast<int>(sizeof(val)); ++i) {
      loc[i] = ptr[i];
   }
}

#endif // SRAM_HPP
