#include "gba.hpp"

#include "animation.hpp"
#include "common_classes.hpp"
#include "static_vector.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/font.hpp"
#include "generated/obj_pal0.hpp"
#include "generated/snake_walk.hpp"
#include "generated/test_song.hpp"
#include "generated/test_song2.hpp"
#include "generated/walk.hpp"

#include <algorithm>
#include <random>
#include <ranges>
#include <utility>

volatile std::uint16_t* sound_enable = (std::uint16_t*)0x4000084;
volatile std::uint16_t* sound_control_h = (std::uint16_t*)0x4000082;
volatile std::uint32_t* fifo_a_data = (std::uint32_t*)0x40000A0;
volatile std::uint16_t* time_counter = (std::uint16_t*)0x4000100;
volatile std::uint16_t* time_control = (std::uint16_t*)0x4000102;
volatile std::uint16_t* time_counter2 = (std::uint16_t*)0x4000104;
volatile std::uint16_t* time_control2 = (std::uint16_t*)0x4000106;

std::array<std::int8_t, 256> music_buffer;

constexpr std::array<std::uint16_t, 128> step_sizes = []() {
   constexpr auto samp_freq = 32768;
   std::array<std::uint16_t, 128> to_ret;
   for (std::size_t i = 0; i < to_ret.size(); ++i) {
      // https://en.wikipedia.org/wiki/MIDI_tuning_standard
      const auto freq = std::pow(2, (i - 69.0) / 12.0) * 440.0;
      // I don't really know why this number is the right number
      // since it feels like it should have to later be divided by 65536,
      // but it works, sooooooo whatever
      to_ret[i] = std::round(180.0 * 360.0 * freq / samp_freq);
   }
   return to_ret;
}();

constexpr std::array<std::int8_t, 65536> sin_values = []() {
   std::array<std::int8_t, 65536> to_ret;
   for (int i = 0; i < 65536; ++i) {
      to_ret[i] = 127 * sin(i * 360.0 * std::numbers::pi / 180.0 / 65536.0);
   }
   return to_ret;
}();

constexpr std::array<std::int8_t, 65536> triangle_values = []() {
   std::array<std::int8_t, 65536> to_ret;
   for (int i = 0; i < 65536; ++i) {
      const auto inner_value = i / 65536.0 - std::floor(i / 65536.0 + .5);
      to_ret[i] = 127 * (2.0 * std::abs(2.0 * inner_value) - 1);
   }
   return to_ret;
}();

constexpr std::array<std::int8_t, 65536> sawtooth_values = []() {
   std::array<std::int8_t, 65536> to_ret;
   for (int i = 0; i < 65536; ++i) {
      to_ret[i] = 127 * 2.0 * (i / 65536.0 - std::floor(i / 65536.0 + .5));
   }
   return to_ret;
}();

// Having this be a lookup rather than calculating makes the sound not corrupt
// Ugh, I dunno what's going on but there's some weirdness with the sound
constexpr std::array<std::int8_t, 65536> square_values = []() {
   std::array<std::int8_t, 65536> to_ret;
   for (int i = 0; i < 65536; ++i) {
      to_ret[i] = sin_values[i] >= 0 ? 127 : -128;
   }
   return to_ret;
}();

struct track_playback_data {
   std::uint16_t current_len = 0;
   std::uint16_t current_note = 0;
   std::uint16_t wave_loc = 0;
};

struct song_playback_data {
   track_playback_data track_info[4];
};

enum class wave_type {
   sine,
   triangle,
   sawtooth,
   square
};

struct instrument {
   // all are in 1/128 seconds

   std::int8_t max_level;
   std::int8_t sustain_level;
   std::uint16_t attack_len;
   std::uint16_t decay_len;
   std::uint16_t release_len;
   wave_type type;
};

instrument test_instr{
   .max_level = 127, .sustain_level = 110, .attack_len = 32, .decay_len = 4, .release_len = 8, .type = wave_type::sine};

// Separate so THUMB code is emitted
void interrupt_handler_impl()
{
   static song_playback_data play_info;
   using namespace gba::dma_opt;
   using namespace gba::lcd_opt;
   volatile std::uint16_t* interrupt_acknowledge = (std::uint16_t*)0x4000202;
   // Acknowledge timer 1 overflow (the only interrupt we do)
   *interrupt_acknowledge = 0b0000'0000'0001'0000;

   // Follow notes of the song
   std::array<std::uint16_t, 4> step_size{{0, 0, 0, 0}};
   std::array<std::int8_t, 4> volumes{{0, 0, 0, 0}};
   for (int i = 0; i < std::ssize(play_info.track_info); ++i) {
      auto& track_data = play_info.track_info[i];
      const auto& track = test_song2::song.tracks[i];
      const auto& cur_note = track->notes[track_data.current_note];
      track_data.current_len += 1;
      // Calculate volume
      if (cur_note.is_rest()) {
         volumes[i] = 0;
      }
      else if (track_data.current_len < test_instr.attack_len) {
         // attack
         const auto attack_progress = track_data.current_len;
         volumes[i] = (test_instr.max_level * attack_progress) / test_instr.attack_len;
      }
      else if (track_data.current_len < test_instr.attack_len + test_instr.decay_len) {
         // decay
         const auto decay_progress = track_data.current_len - test_instr.attack_len;
         const auto decay_amount = test_instr.max_level - test_instr.sustain_level;
         volumes[i] = test_instr.max_level - (decay_amount * decay_progress) / test_instr.decay_len;
         // test = test_instr.max_level - (decay_amount * decay_progress) / test_instr.decay_len;
         // volumes[i] = test_instr.sustain_level;
      }
      else if (track_data.current_len > cur_note.length - test_instr.release_len) {
         // release
         const auto release_progress = track_data.current_len - (cur_note.length - test_instr.release_len);
         volumes[i] = test_instr.sustain_level - (release_progress * test_instr.sustain_level) / test_instr.release_len;
      }
      else {
         // Otherwise we're at sustain
         volumes[i] = test_instr.sustain_level;
      }

      if (track_data.current_len == cur_note.length) {
         // End of the note; step to next note
         if (track_data.current_note == track->num_notes - 1) {
            track_data.current_note = track->loop_point;
         }
         else {
            track_data.current_note += 1;
         }
         track_data.current_len = 0;
      }

      step_size[i] = step_sizes[cur_note.index];
   }

   for (auto& s : music_buffer) {
      int8_t write_value = 0;
      for (int i = 0; i < std::ssize(step_size); ++i) {
         auto& wave_loc = play_info.track_info[i].wave_loc;
         wave_loc += step_size[i];
         wave_loc %= std::size(sin_values);
         const std::int8_t wave_val = [&]() -> std::int8_t {
            switch (test_instr.type) {
               using enum wave_type;
            case sine: return sin_values[wave_loc];
            case triangle: return triangle_values[wave_loc];
            case sawtooth: return sawtooth_values[wave_loc];
            case square: return square_values[wave_loc];
            }
            std::unreachable();
         }();
         write_value += volumes[i] * wave_val / 4 / 128;
      }

      s = write_value;
   }

   // Reset the sound
   gba::dma1.set_options(gba::dma_options{}.set(enable::off));
   gba::dma1.set_options(gba::dma_options{}
                            .set(dest_addr_cntrl::fixed)
                            .set(source_addr_cntrl::increment)
                            .set(repeat::on)
                            .set(transfer_type::bits_32)
                            .set(start_timing::special)
                            .set(irq::disable)
                            .set(enable::on));
}

[[gnu::target("arm")]] void interrupt_handler() { interrupt_handler_impl(); }

struct walker {
   int x;
   int y;
   int x_change;
   int y_change;
   bool idle;
   obj_animation_handler handler;
};

void walk_handler(walker& to_walk, gba::obj obj) noexcept
{
   if (!to_walk.idle && to_walk.x_change == 0 && to_walk.y_change == 0) {
      constexpr std::array<std::pair<const obj_animation_frame*, const obj_animation_frame*>, 4> idle_mapping{
         {{animations::walk_left, animations::walk_left_idle},
          {animations::walk_right, animations::walk_right_idle},
          {animations::walk_down, animations::walk_down_idle},
          {animations::walk_up, animations::walk_up_idle}}};
      for (const auto& [from, to] : idle_mapping) {
         if (to_walk.handler.current_animation() == from) {
            to_walk.handler.change_animation(obj, to);
         }
      }
      to_walk.idle = true;
   }
   else if (to_walk.x != 0 || to_walk.y_change != 0) {
      to_walk.idle = false;
   }

   if (to_walk.y_change < 0) {
      to_walk.handler.change_animation(obj, animations::walk_up);
   }
   else if (to_walk.y_change > 0) {
      to_walk.handler.change_animation(obj, animations::walk_down);
   }
   else if (to_walk.x_change < 0) {
      to_walk.handler.change_animation(obj, animations::walk_left);
   }
   else if (to_walk.x_change > 0) {
      to_walk.handler.change_animation(obj, animations::walk_right);
   }

   to_walk.x += to_walk.x_change;
   to_walk.y += to_walk.y_change;

   obj.set_loc(to_walk.x, to_walk.y);
   to_walk.handler.step_animation(obj);
}

int main()
{
   gba::set_fast_mode();

   // Copy palettes in
   gba::dma3_copy(std::begin(obj_pal0::palette), std::end(obj_pal0::palette), gba::obj_palette_addr32(0));
   gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::bg_palette_addr32(0));

   gba::lcd.set_options(gba::lcd_options{}
                           .set(gba::lcd_opt::forced_blank::off)
                           .set(gba::lcd_opt::display_bg0::on)
                           .set(gba::lcd_opt::bg_mode::mode_0)
                           .set(gba::lcd_opt::display_obj::on)
                           .set(gba::lcd_opt::obj_char_mapping::one_dimensional));

   for (int i = 0; i < 128; ++i) {
      gba::obj{i}.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
   }

   gba::keypad_status keypad;

   static_vector<walker, 128> walkers;

   std::minstd_rand0 prng;

   std::size_t frame_counter = 0;

   // Sound A enable left/right and timer 0
   *sound_enable = 0b0000'0000'1000'0000;
   *sound_control_h = 0b0000'1011'0000'1110;
   // Enable sound
   *(volatile std::uint16_t*)(0x4000080) = 0b1111'1111'0111'0111;

   // Set timer one to count-up when the previous overflows
   // Also set it to cause an interrupt when the number of cycles overflows
   *time_counter2 = 0x10000 - sizeof(music_buffer);
   *time_control2 = 0b0000'0000'1100'0100;
   using func_ptr = void (*)();
   volatile func_ptr* interrupt_ptr = (func_ptr*)(0x3007FFC);
   *interrupt_ptr = &interrupt_handler;
   volatile std::uint16_t* master_interrupt_control = (std::uint16_t*)0x4000208;
   volatile std::uint16_t* interrupt_enable = (std::uint16_t*)0x4000200;
   *master_interrupt_control = 1;
   // Timer 1
   *interrupt_enable = 0b0000'0000'0001'0000;
   // Audio is signed 8-bit
   // want 32.768 kHz, start with 16.78MHz
   // Note that it counts up from the counter, so a higher value
   // means more frequent transfers
   // enable timer and set scaler to 256
   // 16.78MHz / 256 / 2 = ~32768Hz
   *time_counter = 0x10000 - 2;
   *time_control = 0b0000'0000'1000'0010;
   // Enable sound
   *(volatile std::uint16_t*)(0x4000080) = 0b1111'1111'0111'0111;
   using namespace gba::dma_opt;
   gba::dma1.set_source(music_buffer.data());
   gba::dma1.set_destination((void*)fifo_a_data);
   gba::dma1.set_options(gba::dma_options{}
                            .set(dest_addr_cntrl::fixed)
                            .set(source_addr_cntrl::increment)
                            .set(repeat::on)
                            .set(transfer_type::bits_32)
                            .set(start_timing::special)
                            .set(irq::disable)
                            .set(enable::on));

   while (true) {
      while (!gba::in_vblank()) {}
      while (gba::in_vblank()) {}

      frame_counter += 1;
      keypad.update();

      if (keypad.l_pressed() && walkers.size() > 0) {
         walkers.pop_back();
         const auto obj = gba::obj{static_cast<int>(walkers.size())};
         obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
      }
      else if (keypad.r_pressed() && walkers.size() < walkers.max_size()) {
         const auto x = std::uniform_int_distribution<std::uint16_t>{0, 240}(prng);
         const auto y = std::uniform_int_distribution<std::uint16_t>{0, 160}(prng);
         const auto obj = gba::obj{static_cast<int>(walkers.size())};
         const auto tile_no = static_cast<std::uint16_t>(walkers.size() * 2);
         walkers.push_back(walker{
            x, y, 0, 0, false, obj_animation_handler{obj, tile_no, animations::walk_down_idle, obj_pal0::snake_walk}});
         walk_handler(walkers.back(), obj);
         // Set the relevant properties so the sprite shows up properly (always one past the last sprite)
         obj.set_loc(x, y);
         obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable).set(gba::obj_opt::shape::vertical));
         obj.set_attr1(gba::obj_attr1_options{}.set(gba::obj_opt::size::v8x16));
      }

      if (keypad.start_pressed()) {
         test_instr.type = static_cast<wave_type>((static_cast<int>(test_instr.type) + 1) % 4);
      }

      if (keypad.left_pressed()) {
         test_instr.attack_len -= 1;
      }
      else if (keypad.right_pressed()) {
         test_instr.attack_len += 1;
      }

      std::ranges::sort(walkers, std::greater<>{}, [](const auto& w) { return w.y; });

      // Randomly assign movement every once in a while
      if (frame_counter % 8 == 0) {
         for (auto& walk : walkers) {
            walk.x_change = std::uniform_int_distribution{-1, 1}(prng);
            walk.y_change = std::uniform_int_distribution{-1, 1}(prng);
         }
      }

      // Can't use enumerate since we need a non-const reference to the walkers
      for (std::size_t i = 0; i < walkers.size(); ++i) {
         walk_handler(walkers[i], gba::obj{static_cast<int>(i)});
      }
   }
}
