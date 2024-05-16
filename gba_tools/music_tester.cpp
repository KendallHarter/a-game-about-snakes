// A simple tool to test out various ADSR envelopes
// The code here is messy and will likely not be updated
// except to add new songs

#include "gba.hpp"

#include "animation.hpp"
#include "common_classes.hpp"
#include "static_vector.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/font.hpp"
#include "generated/test_song.hpp"
#include "generated/test_song2.hpp"
#include "generated/test_song3.hpp"

#include <algorithm>
#include <cstring>
#include <format>
#include <random>
#include <ranges>
#include <utility>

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
      to_ret[i] = sin_values[i] >= 0 ? 127 : -127;
   }
   return to_ret;
}();

struct track_playback_data {
   std::uint16_t current_len = 0;
   std::uint16_t current_note = 0;
   std::uint16_t wave_loc = 0;

   void reset() noexcept
   {
      current_len = 0;
      current_note = 0;
   }
};

struct song_playback_data {
   track_playback_data track_info[4];

   void reset() noexcept
   {
      for (auto& track : track_info) {
         track.reset();
      }
   }
};

enum class wave_type {
   sine,
   triangle,
   sawtooth,
   square
};

const char* to_c_str(wave_type t)
{
   switch (t) {
      using enum wave_type;
   case sine: return "sine";
   case triangle: return "triangle";
   case sawtooth: return "sawtooth";
   case square: return "square";
   }
   std::unreachable();
}

struct instrument {
   // all are in 1/128 seconds

   std::int8_t max_level;
   std::int8_t sustain_level;
   std::int8_t attack_len;
   std::int8_t decay_len;
   std::int8_t release_len;
   wave_type type;
};

instrument test_instr{
   .max_level = 127,
   .sustain_level = 127,
   .attack_len = 4,
   .decay_len = 0,
   .release_len = 0,
   .type = wave_type::square};

song_playback_data play_info;
int cur_song = 0;

const song_data songs[] = {
   test_song::song,
   test_song2::song,
   test_song3::song,
};

[[gnu::section(".ewram")]] int scanlines_taken;

// Separate so THUMB code is emitted
void interrupt_handler() noexcept
{
   using namespace gba::dma_opt;
   using namespace gba::lcd_opt;
   const auto start = gba::current_scanline();
   gba::acknowledge_interrupts(gba::interrupt_flag::timer_1_overflow);

   // Follow notes of the song
   std::array<std::uint16_t, 4> step_size{{0, 0, 0, 0}};
   std::array<std::int8_t, 4> volumes{{0, 0, 0, 0}};

   // Surprisingly, using a look-up table didn't speed this up much at all
   for (int i = 0; i < std::ssize(play_info.track_info); ++i) {
      auto& track_data = play_info.track_info[i];
      const auto& track = songs[cur_song].tracks[i];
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

      step_size[i] = step_sizes[cur_note.index];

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
   }

   for (auto& s : music_buffer) {
      std::int8_t write_value = 0;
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

   const auto end = gba::current_scanline();

   // Don't write values that'd be negative
   if (end > start) {
      scanlines_taken = end - start;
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

volatile std::uint16_t* bg_screen_loc_at(gba::bg_opt::screen_base_block loc, int x, int y) noexcept
{
   return gba::bg_screen_loc16(loc) + x + y * 32;
}

void write_at(gba::bg_opt::screen_base_block loc, const char* to_write, const int x, const int y) noexcept
{
   int write_x = x;
   int write_y = y;
   for (int i = 0; to_write[i] != '\0'; ++i) {
      if (to_write[i] == '\n') {
         write_x = x;
         write_y += 1;
      }
      else {
         *bg_screen_loc_at(loc, write_x, write_y) = to_write[i];
         write_x += 1;
      }
   }
}

inline constexpr char arrow = '\x04';

int main()
{
   gba::set_fast_mode();

   const auto write_bg0 = [&](const char* c, int x, int y) { write_at(gba::bg_opt::screen_base_block::b62, c, x, y); };

   const auto write_bg0_char
      = [&](char c, int x, int y) { *bg_screen_loc_at(gba::bg_opt::screen_base_block::b62, x, y) = c; };

   // Copy palette and font in
   gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::bg_palette_addr32(0));
   gba::dma3_copy(
      std::begin(bg_pal0::font), std::end(bg_pal0::font), gba::bg_char_loc32(gba::bg_opt::char_base_block::b0));
   const auto start = gba::bg_screen_loc32(gba::bg_opt::screen_base_block::b62);
   std::fill(start, start + 32 * 32, 0x20202020);

   gba::lcd.set_options(gba::lcd_options{}
                           .set(gba::lcd_opt::forced_blank::off)
                           .set(gba::lcd_opt::display_bg0::on)
                           .set(gba::lcd_opt::bg_mode::mode_0)
                           .set(gba::lcd_opt::display_obj::on)
                           .set(gba::lcd_opt::obj_char_mapping::one_dimensional));

   {
      using namespace gba::bg_opt;
      gba::bg0.set_options(gba::bg_options{}
                              .set(priority::p0)
                              .set(char_base_block::b0)
                              .set(mosaic::disable)
                              .set(colors_palettes::c16_p16)
                              .set(screen_base_block::b62)
                              .set(display_area_overflow::transparent)
                              .set(screen_size::text_256x256));
   }

   for (int i = 0; i < 128; ++i) {
      gba::obj{i}.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));
   }

   gba::keypad_status keypad;

   // Sound A enable left/right and timer 0
   gba::enable_sound();
   gba::set_dma_sound_mixing(gba::dma_sound_mixing_options{}
                                .set(gba::sound_opt::dma_sound_a_left::enable)
                                .set(gba::sound_opt::dma_sound_a_right::enable)
                                .set(gba::sound_opt::dma_sound_a_volume::p100)
                                .set(gba::sound_opt::dma_sound_a_timer::t0));

   gba::timer1.set_options_and_reload_count(
      0x10000 - sizeof(music_buffer),
      gba::timer_options{}
         .set(gba::timer_opt::count_up::enable)
         .set(gba::timer_opt::irq::enable)
         .set(gba::timer_opt::timer_enable::start));
   gba::set_interrupt_handler(interrupt_handler);
   gba::master_enable_interrupts();
   gba::enable_interrupts(gba::interrupt_flag::timer_1_overflow);
   // Audio is signed 8-bit
   // want 32.768 kHz, start with 16.78MHz
   // Note that it counts up from the counter, so a higher value
   // means more frequent transfers
   // enable timer and set scaler to 256
   // 16.78MHz / 256 / 2 = ~32768Hz
   gba::timer0.set_options_and_reload_count(
      0x10000 - 2, gba::timer_options{}.set(gba::timer_opt::prescaler::f_256).set(gba::timer_opt::timer_enable::start));
   using namespace gba::dma_opt;
   gba::dma1.set_source(music_buffer.data());
   gba::dma1.set_destination(gba::fifo_a_data());
   gba::dma1.set_options(gba::dma_options{}
                            .set(dest_addr_cntrl::fixed)
                            .set(source_addr_cntrl::increment)
                            .set(repeat::on)
                            .set(transfer_type::bits_32)
                            .set(start_timing::special)
                            .set(irq::disable)
                            .set(enable::on));

   // option name, value, unused
   std::tuple<const char*, int, int> options[]{
      {"Song", cur_song, 1},
      {"Attack", test_instr.attack_len, 2},
      {"Decay", test_instr.decay_len, 2},
      {"Sustain", test_instr.sustain_level, 1},
      {"Release", test_instr.release_len, 2},
      {"Max Level", test_instr.max_level, 1},
   };

   int type = static_cast<int>(test_instr.type);
   int option = 0;

   write_bg0("L = +/- 10\nR = +/- 100\nStart = Reset Song", 0, 10);

   while (true) {
      while (!gba::in_vblank()) {}
      while (gba::in_vblank()) {}

      keypad.update();

      // Scanlines taken
      write_bg0(std::format("Scanlines taken: {: <3}", scanlines_taken).c_str(), 0, 15);
      constexpr auto scanlines_per_frame = 263;
      constexpr auto scanlines_per_second = scanlines_per_frame * 60;
      write_bg0(std::format("Scanlines/sec: {: >6}/{}", scanlines_taken * 128, scanlines_per_second).c_str(), 0, 16);
      write_bg0(
         std::format("     {:5.3}% of time", 100.0 * scanlines_taken * 128.0 / scanlines_per_second).c_str(), 0, 17);

      // Special option
      write_bg0(std::format("{: <10}", to_c_str(static_cast<wave_type>(type))).c_str(), 1, 0);

      for (int i = 0; i < std::ssize(options); ++i) {
         const auto str = std::format("{} {: >5}", std::get<0>(options[i]), std::get<1>(options[i]));
         write_bg0(str.c_str(), 1, i + 1);
      }

      // Reset song on start
      if (keypad.start_pressed()) {
         play_info.reset();
      }

      // Handle up/down selection
      const auto old_option = option;

      if (keypad.down_pressed()) {
         option += 1;
      }
      else if (keypad.up_pressed()) {
         option -= 1;
      }

      option = std::clamp(option, 0, static_cast<int>(std::ssize(options)));

      write_bg0_char(' ', 0, old_option);
      write_bg0_char(arrow, 0, option);

      // Handle adjustment
      int adj = 0;
      int adj_amount = 1;
      if (keypad.l_held()) {
         adj_amount = 10;
      }
      else if (keypad.r_held()) {
         adj_amount = 100;
      }
      if (keypad.left_pressed()) {
         adj -= adj_amount;
      }
      else if (keypad.right_pressed()) {
         adj += adj_amount;
      }

      // Special case for wave form and song
      if (option == 0) {
         type += adj;
         type = std::clamp(type, 0, 3);
         test_instr.type = static_cast<wave_type>(type);
      }
      else if (option == 1) {
         if (adj != 0) {
            play_info.reset();
         }
         cur_song += adj;
         cur_song = std::clamp(cur_song, 0, static_cast<int>(std::ssize(songs) - 1));
         std::get<1>(options[0]) = cur_song;
      }
      else {
         std::get<1>(options[option - 1]) += adj;
         auto& value = std::get<1>(options[option - 1]);
         // Note that this restricts the lengths to ~1 second but that's OK I think
         value = std::clamp(value, 0, 127);
         // This is messy but whatever
         switch (option) {
         case 2: test_instr.attack_len = value; break;
         case 3: test_instr.decay_len = value; break;
         case 4: test_instr.sustain_level = value; break;
         case 5: test_instr.release_len = value; break;
         case 6: test_instr.max_level = value; break;
         }
      }
   }
}
