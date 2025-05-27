#ifndef FIXED_POINT_HPP
#define FIXED_POINT_HPP

#include <cassert>
#include <cmath>
#include <concepts>
#include <cstdint>

// TODO: Make this work with larger types?
template<std::size_t IntegerBits, std::size_t FractionBits, bool IsSigned = true>
   requires(static_cast<std::size_t>(IsSigned) + IntegerBits + FractionBits <= 8)
struct fixed_point {
   template<std::floating_point T>
   explicit consteval fixed_point(const T& float_val) noexcept
   {
      if constexpr (IsSigned) {
         const auto is_negative = float_val < 0;
         double integral;
         const auto fraction = std::abs(std::modf(float_val, &integral));
         integral = std::abs(integral);
         assert(integral <= max_integer);
         const auto frac_part = static_cast<int>(fraction * (max_fraction + 1));
         value_ = (static_cast<int>(integral) << FractionBits) | frac_part;
         if (is_negative) {
            value_ |= 0b1000'0000;
         }
      }
      else {
         assert(float_val >= 0);
         double integral;
         const auto fraction = std::abs(std::modf(float_val, &integral));
         integral = std::abs(integral);
         assert(integral <= max_integer);
         const auto frac_part = static_cast<int>(fraction * (max_fraction + 1));
         value_ = (static_cast<int>(integral) << FractionBits) | frac_part;
      }
   }

   explicit constexpr fixed_point(std::uint8_t val) noexcept : value_{static_cast<std::uint8_t>(val << FractionBits)}
   {
      assert(val <= max_integer);
   }

   struct from_raw_struct {};
   static inline constexpr auto from_raw = from_raw_struct{};
   constexpr fixed_point(from_raw_struct, std::uint8_t val) noexcept : value_{val} {}

   explicit consteval operator double() const noexcept { return to_double(); }

   consteval double to_double() const noexcept
   {
      if constexpr (IsSigned) {
         const auto fraction = value_ & max_fraction;
         const auto integer = (value_ & (max_integer << FractionBits)) >> FractionBits;
         const auto is_negative = value_ & 0b1000'0000;
         const auto base_val = integer + static_cast<double>(fraction) / std::pow(2, FractionBits);

         return is_negative ? -base_val : base_val;
      }
      else {
         const auto fraction = value_ & max_fraction;
         const auto integer = (value_ & (max_integer << FractionBits)) >> FractionBits;
         return integer + static_cast<double>(fraction) / std::pow(2, FractionBits);
      }
   }

   constexpr int fraction_part_as_abs_int() const noexcept { return value_ & max_fraction; }

   constexpr int int_part_as_abs_int() const noexcept
   {
      return (value_ & (max_integer << FractionBits)) >> FractionBits;
   }

   constexpr auto raw_value() const noexcept { return value_; }

   constexpr bool is_negative() const noexcept { return IsSigned && (value_ & 0b1000'0000); }

   template<std::unsigned_integral T>
   constexpr friend std::int32_t operator*(T lhs, fixed_point rhs) noexcept
   {
      if constexpr (IsSigned) {
         const auto base_val = static_cast<std::uint32_t>(lhs * (rhs.value_ & 0b0111'1111)) >> FractionBits;
         return rhs.is_negative() ? -base_val : base_val;
      }
      else {
         return static_cast<std::uint32_t>(lhs * rhs.value_) >> FractionBits;
      }
   }

   template<std::unsigned_integral T>
   constexpr friend std::int32_t operator*(fixed_point lhs, T rhs) noexcept
   {
      return rhs * lhs;
   }

   template<std::integral T>
   friend constexpr auto operator<=>(const fixed_point& lhs, const T& rhs) noexcept
   {
      if (lhs.is_negative()) {
         return -(lhs.value_ & 0x7F) <=> rhs << FractionBits;
      }
      else {
         return lhs.value_ <=> rhs << FractionBits;
      }
   }

   template<std::integral T>
   friend constexpr auto operator==(const fixed_point& lhs, const T& rhs) noexcept
   {
      if (lhs.is_negative()) {
         return -(lhs.value_ & 0x7F) == rhs << FractionBits;
      }
      else {
         return lhs.value_ == rhs << FractionBits;
      }
   }

   static constexpr auto max_fraction = (1 << FractionBits) - 1;
   static constexpr auto max_integer = (1 << IntegerBits) - 1;

   static consteval fixed_point max_value() noexcept
   {
      return fixed_point{from_raw, (max_integer << FractionBits) | max_fraction};
   }

   // public so this can be standard layout
   std::uint8_t value_;
};

template<std::size_t IntegerBits, std::size_t FractionBits>
using unsigned_fixed_point = fixed_point<IntegerBits, FractionBits, false>;

#endif // FIXED_POINT_HPP
