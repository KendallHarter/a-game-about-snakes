#ifndef COMMON_CLASSES_HPP
#define COMMON_CLASSES_HPP

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <span>
#include <utility>

// Represents a single frame of an animation
struct obj_animation_frame {
   // Duration in frames
   std::uint8_t duration;

   // Holds vflip, hflip, should palette change, and palette number
   std::uint8_t various_data;

   // The size of the sprite (number of 32-bit words)
   // This is only included per frame because we have 8 bits to spare
   std::uint8_t sprite_size;

   // The index of the next frame of animation
   std::uint8_t next_frame;

   // Offset for the graphics for this frame
   std::uint16_t graphic_offset;

   std::uint8_t palette_num() const noexcept { return various_data & 0x0F; }

   bool vflip() const noexcept { return various_data & 0b0001'0000; }

   bool hflip() const noexcept { return various_data & 0b0010'0000; }

   bool change_palette() const noexcept { return various_data & 0b0100'0000; }
};

// Represents a single note in a song
struct song_note {
   // The (MIDI) index of the note to play
   // A value of 255 indicates that it is a rest
   std::uint8_t index;

   // The index of ADSR packet to use for this note
   std::uint8_t instrument_index;

   // The length of this note
   // This is in 256 / 32768 (1/128) seconds per unit
   // This is due to the buffer being 256 bytes, and the playback frequency being 32768Hz
   std::uint16_t length;

   constexpr bool is_rest() const noexcept { return index == 255; }
};

// Represents data needed to play a track in a song
struct track_data {
   // The number of notes in the song
   std::uint16_t num_notes;

   // The loop point of the song (what note index to play after hitting the end of the track)
   std::uint16_t loop_point;

   // The notes that compose the song
   const song_note* notes;

   template<std::size_t N>
   constexpr track_data(const song_note (&notes)[N], std::uint16_t loop_point) noexcept
      : num_notes{static_cast<std::uint16_t>(N)}, loop_point{loop_point}, notes{notes}
   {
      static_assert(N <= 0xFFFF);
   }
};

struct song_data {
   const track_data* tracks[4];
};

// Empty notes/track for songs that use less than 4 tracks
inline constexpr song_note null_note_data[1]{{255, 0, 0xFFFF}};
inline constexpr track_data null_track{null_note_data, 0};

struct walker_event {
   std::uint16_t x;
   std::uint16_t y;
   std::uint16_t event_index;
   std::uint16_t init_event_index;

   // TODO: Better way to represent palette information?

   std::uint8_t palette_no;
   bool moves;
   const std::uint32_t* graphics;
   const obj_animation_frame* default_anim;
};

// Events that trigger upon colliding xor interacting with them
struct trigger_event {
   std::uint16_t x;
   std::uint16_t y;
   std::uint16_t width;
   std::uint16_t height;
   std::uint16_t event_index;
};

struct treasure_chest {
   std::uint16_t x;
   std::uint16_t y;
   std::uint16_t flag_index;
   std::uint16_t contents;
};

struct event_layer {
   std::span<const walker_event> walker_events;
   std::span<const trigger_event> collide_trigger_events;
   std::span<const trigger_event> interact_trigger_events;
   std::span<const treasure_chest> treasure_chests;
};

struct map_data {
   std::uint16_t width;
   std::uint16_t height;
   const std::uint16_t* low_priority_tiles;
   const std::uint16_t* high_priority_tiles;
   const event_layer* event_layers;

   constexpr bool is_collision_tile(int x, int y) const noexcept
   {
      // Just use 129 (solid green tile) as the only non-collision for now
      return low_priority_tiles[x + y * width] != 129;
   }
};

enum struct stat : std::int8_t {
   cur_hp,
   cur_mp,
   max_hp,
   max_mp,
   attack,
   defense,
   m_attack,
   m_defense,
   evasion,
   accuracy,
   speed
};

struct base_stats {
   std::uint16_t max_hp;
   std::uint16_t max_mp;
   std::uint16_t attack;
   std::uint16_t defense;
   std::uint16_t m_attack;
   std::uint16_t m_defense;
   std::uint16_t evasion;
   std::uint16_t accuracy;
   std::uint16_t speed;
};

struct enemy {
   const char8_t* name;
   base_stats stats;
   std::uint16_t exp;
   std::uint16_t gold;
   std::array<std::uint32_t, 8> palette;
   std::array<std::uint32_t, 128> sprite;
   std::span<const char8_t> ai;
};

struct combatant {
   std::uint16_t cur_hp;
   std::uint16_t cur_mp;
   base_stats stats;

   constexpr std::uint16_t get_stat(stat to_get) const noexcept
   {
      switch (to_get) {
      case stat::cur_hp: return cur_hp;
      case stat::cur_mp: return cur_mp;
      case stat::max_hp: return stats.max_hp;
      case stat::max_mp: return stats.max_mp;
      case stat::attack: return stats.attack;
      case stat::defense: return stats.defense;
      case stat::m_attack: return stats.m_attack;
      case stat::m_defense: return stats.m_defense;
      case stat::evasion: return stats.evasion;
      case stat::accuracy: return stats.accuracy;
      case stat::speed: return stats.speed;
      }
      std::unreachable();
   }
};

struct battle_background {
   std::array<std::uint32_t, 8> palette;
   std::array<std::uint32_t, 3360> graphic;
};

struct battle {
   std::array<std::uint16_t, 8> enemy_indexes;
   const battle_background* background;
};

enum struct default_target : std::int8_t {
   enemy,
   ally
};

enum struct dead_targetting : std::int8_t {
   can_target,
   cannot_target,
   can_only_target
};

enum struct target_type : std::int8_t {
   single,
   party,
   all,
   self
};

// TODO: Make this work with larger types?
//       Move this to its own header?
//       This could maybe be merged with unsigned_fixed_point?
template<std::size_t IntegerBits, std::size_t FractionBits>
   requires(IntegerBits + FractionBits == 7)
struct fixed_point {
   template<std::floating_point T>
   explicit consteval fixed_point(const T& float_val) noexcept
   {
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
      const auto fraction = value_ & max_fraction;
      const auto integer = (value_ & (max_integer << FractionBits)) >> FractionBits;
      const auto is_negative = value_ & 0b1000'0000;
      const auto base_val = integer + static_cast<double>(fraction) / std::pow(2, FractionBits);

      return is_negative ? -base_val : base_val;
   }

   constexpr int fraction_part_as_abs_int() const noexcept { return value_ & max_fraction; }

   constexpr int int_part_as_abs_int() const noexcept
   {
      return (value_ & (max_integer << FractionBits)) >> FractionBits;
   }

   constexpr auto raw_value() const noexcept { return value_; }

   constexpr bool is_negative() const noexcept { return value_ & 0b1000'0000; }

   template<std::unsigned_integral T>
   constexpr friend std::int32_t operator*(T lhs, fixed_point rhs) noexcept
   {
      const auto is_negative = rhs.value_ & 0b1000'0000;
      const auto base_val = static_cast<unsigned>(lhs * (rhs.value_ & 0b0111'1111)) >> FractionBits;
      return is_negative ? -base_val : base_val;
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
         return lhs.value == rhs << FractionBits;
      }
   }

   static constexpr auto max_fraction = (1 << FractionBits) - 1;
   static constexpr auto max_integer = (0x7F ^ max_fraction) >> FractionBits;

   // public so this can be standard layout
   std::uint8_t value_;
};

// See above comments as they mostly apply here as well
template<std::size_t IntegerBits, std::size_t FractionBits>
   requires(IntegerBits + FractionBits <= 8)
struct unsigned_fixed_point {
   template<std::floating_point T>
   explicit consteval unsigned_fixed_point(const T& float_val) noexcept
   {
      assert(float_val >= 0);
      double integral;
      const auto fraction = std::abs(std::modf(float_val, &integral));
      integral = std::abs(integral);
      assert(integral <= max_integer);
      const auto frac_part = static_cast<int>(fraction * (max_fraction + 1));
      value_ = (static_cast<int>(integral) << FractionBits) | frac_part;
   }

   explicit constexpr unsigned_fixed_point(std::uint8_t val) noexcept
      : value_{static_cast<std::uint8_t>(val << FractionBits)}
   {
      assert(val <= max_integer);
   }

   struct from_raw_struct {};
   static inline constexpr auto from_raw = from_raw_struct{};
   constexpr unsigned_fixed_point(from_raw_struct, std::uint8_t val) noexcept : value_{val} {}

   explicit consteval operator double() const noexcept { return to_double(); }

   consteval double to_double() const noexcept
   {
      const auto fraction = value_ & max_fraction;
      const auto integer = (value_ & (max_integer << FractionBits)) >> FractionBits;
      return integer + static_cast<double>(fraction) / std::pow(2, FractionBits);
   }

   constexpr int fraction_part_as_abs_int() const noexcept { return value_ & max_fraction; }

   constexpr int int_part_as_abs_int() const noexcept
   {
      return (value_ & (max_integer << FractionBits)) >> FractionBits;
   }

   constexpr auto raw_value() const noexcept { return value_; }

   constexpr bool is_negative() const noexcept { return false; }

   template<std::unsigned_integral T>
   constexpr friend std::int32_t operator*(T lhs, unsigned_fixed_point rhs) noexcept
   {
      return static_cast<unsigned>(lhs * rhs.value_) >> FractionBits;
   }

   template<std::unsigned_integral T>
   constexpr friend std::int32_t operator*(unsigned_fixed_point lhs, T rhs) noexcept
   {
      return rhs * lhs;
   }

   template<std::integral T>
   friend constexpr auto operator<=>(const unsigned_fixed_point& lhs, const T& rhs) noexcept
   {
      return lhs.value_ <=> rhs << FractionBits;
   }

   template<std::integral T>
   friend constexpr auto operator==(const unsigned_fixed_point& lhs, const T& rhs) noexcept
   {
      return lhs.value == rhs << FractionBits;
   }

   static constexpr auto max_fraction = (1 << FractionBits) - 1;
   static constexpr auto max_integer = (1 << IntegerBits) - 1;

   std::uint8_t value_;
};

using attack_defense_mult = fixed_point<4, 3>;
using hit_evade_mult = unsigned_fixed_point<4, 4>;
using speed_mult = unsigned_fixed_point<2, 3>;
using damage_mult = unsigned_fixed_point<3, 5>;

struct skill {
   attack_defense_mult attack_multiplier;
   attack_defense_mult defense_multiplier;
   hit_evade_mult hit_multiplier;
   hit_evade_mult evade_multiplier;
   damage_mult min_random_multiplier;
   damage_mult max_random_multiplier;
   std::uint8_t attack_defense_stat;
   std::uint8_t default_targetting_and_dead_targetting_and_speed_mult;
   target_type targetting_type;
   std::uint16_t mp_cost;
   const char8_t* name;

   constexpr stat attack_stat() const noexcept { return static_cast<stat>(attack_defense_stat & 0b0000'0111); }

   constexpr stat defense_stat() const noexcept { return static_cast<stat>((attack_defense_stat & 0b0011'1000) >> 3); }

   constexpr default_target default_targetting() const noexcept
   {
      return static_cast<default_target>(default_targetting_and_dead_targetting_and_speed_mult & 0b0000'0001);
   }

   constexpr dead_targetting dead_targetting_type() const noexcept
   {
      return static_cast<dead_targetting>((default_targetting_and_dead_targetting_and_speed_mult & 0b0000'0110) >> 1);
   }

   constexpr speed_mult speed_multiplier() const noexcept
   {
      return {
         speed_mult::from_raw,
         static_cast<std::uint8_t>((default_targetting_and_dead_targetting_and_speed_mult & 0b1111'1000) >> 3)};
   }
};

namespace detail {

template<std::size_t>
struct uint_width;

template<>
struct uint_width<1> {
   using type = std::uint8_t;
};

template<>
struct uint_width<2> {
   using type = std::uint16_t;
};

template<std::size_t>
struct int_width;

template<>
struct int_width<1> {
   using type = std::int8_t;
};

template<>
struct int_width<2> {
   using type = std::int16_t;
};

} // namespace detail

template<std::size_t N>
using uint_width = detail::uint_width<N>::type;

template<std::size_t N>
using int_width = detail::int_width<N>::type;

#endif // COMMON_CLASSES_HPP
