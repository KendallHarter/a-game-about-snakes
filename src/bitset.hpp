#ifndef BITSET_HPP
#define BITSET_HPP

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <ranges>

// This is used instead of std::bitset so that the underlying bits
// can be written/read as raw data
template<std::size_t N>
struct bitset {
public:
   constexpr bitset() noexcept { std::ranges::fill(data_, 0); }

   constexpr void set(std::size_t bit_no) noexcept
   {
      const auto loc = bit_no / 32;
      const auto shift_no = bit_no - loc * 32;
      data_[loc] |= 1 << shift_no;
   }

   constexpr void clear(std::size_t bit_no) noexcept
   {
      const auto loc = bit_no / 32;
      const auto shift_no = bit_no - loc * 32;
      data_[loc] &= ~(1 << shift_no);
   }

   constexpr bool is_set(std::size_t bit_no) const noexcept
   {
      const auto loc = bit_no / 32;
      const auto shift_no = bit_no - loc * 32;
      return data_[loc] & (1 << shift_no);
   }

   constexpr bool is_clear(std::size_t bit_no) const noexcept { return !is_set(bit_no); }

   constexpr std::size_t count() const noexcept
   {
      return std::ranges::fold_left(data_, std::size_t{0}, [](auto sum, auto val) { return sum + std::popcount(val); });
   }

   constexpr std::uint32_t* data() noexcept { return &data_[0]; }
   constexpr const std::uint32_t* data() const noexcept { return &data_[0]; }

   constexpr std::size_t size() const noexcept { return N; }

   constexpr std::size_t num_bytes() const noexcept { return num_bytes_; }

private:
   static constexpr auto num_bytes_ = static_cast<std::size_t>(std::ceil(N / 8.0));

public:
   // This needs to be public to guarantee standard layout
   std::array<std::uint32_t, static_cast<std::size_t>(std::ceil(num_bytes_ / 4.0))> data_;
};

#endif // BITSET_HPP
