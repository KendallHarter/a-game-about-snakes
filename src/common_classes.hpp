#ifndef COMMON_CLASSES_HPP
#define COMMON_CLASSES_HPP

#include "fixed_point.hpp"

#include <array>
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

// Represents a single "keyframe" of a battle animation
struct battle_anim_keyframe {
   // Which frame of the animation to use
   std::uint8_t frame_graphics;

   // Duration in frames
   std::uint8_t duration;

   // The x change per frame
   std::int8_t delta_x;

   // The y change per frame
   std::int8_t delta_y;
};

// Represents a battle animation
struct battle_anim {
   std::int8_t enemy_start_x_offset;
   std::int8_t enemy_start_y_offset;
   std::int8_t player_start_x_offset;
   std::int8_t player_start_y_offset;
   std::array<std::uint32_t, 8> palette;
   const std::uint32_t* graphics;
   std::span<const battle_anim_keyframe> keyframes;
};

// Represents a single note in a song
struct song_note {
   // The (MIDI) index of the note to play
   // A value of 255 indicates that it is a rest
   std::uint8_t index;

   // The index of the instrument to use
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

// The event data iteself
struct event_data {
   std::uint16_t deactivate_flag_index;
   std::span<const char8_t> data;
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
      // Also use another tile that's just solid yellow
      // ...and the arrow tiles + snow tile; this is obviously not going to scale
      // for future projects, but it works fine enough for now
      const auto tile = low_priority_tiles[x + y * width] & (1024 - 1);
      return tile != 129 && tile != 129 + 18 && tile != 129 + 22 && tile != 129 + 23 && tile != 129 + 24;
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
   accuracy,
   evasion,
   speed
};

struct base_stats {
   std::uint16_t max_hp;
   std::uint16_t max_mp;
   std::uint16_t attack;
   std::uint16_t defense;
   std::uint16_t m_attack;
   std::uint16_t m_defense;
   std::uint16_t accuracy;
   std::uint16_t evasion;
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
      case stat::accuracy: return stats.accuracy;
      case stat::evasion: return stats.evasion;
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

using attack_defense_mult = fixed_point<4, 3>;
using hit_evade_mult = unsigned_fixed_point<4, 3>;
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
   std::uint16_t exp_cost;
   const char8_t* name;
   const char8_t* description;
   const battle_anim* anim;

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
