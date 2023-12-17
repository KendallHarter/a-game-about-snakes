#ifndef BITSET_HPP
#define BITSET_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// This is used instead of std::bitset so that the underlying bits
// can be written/read as raw data
template<std::size_t N>
struct bitset {
public:
   constexpr bitset() noexcept { std::ranges::fill(data_, 0); }

   constexpr void set(std::size_t bit_no) noexcept
   {
      const auto loc = bit_no / 8;
      const auto shift_no = bit_no - loc * 8;
      data_[loc] |= 1 << shift_no;
   }

   constexpr void clear(std::size_t bit_no) noexcept
   {
      const auto loc = bit_no / 8;
      const auto shift_no = bit_no - loc * 8;
      data_[loc] &= ~(1 << shift_no);
   }

   constexpr bool is_set(std::size_t bit_no) noexcept
   {
      const auto loc = bit_no / 8;
      const auto shift_no = bit_no - loc * 8;
      return data_[loc] & (1 << shift_no);
   }

   constexpr std::uint8_t* data() noexcept { return &data_[0]; }
   constexpr const std::uint8_t* data() const noexcept { return &data_[0]; }

   constexpr std::size_t size() const noexcept { return N; }

   constexpr std::size_t num_bytes() const noexcept { return num_bytes_; }

private:
   static constexpr auto num_bytes_ = static_cast<std::size_t>(std::ceil(N / 8.0));

public:
   // This needs to be public to guarantee standard layout
   std::array<std::uint8_t, num_bytes_> data_;
};

#endif // BITSET_HPP
