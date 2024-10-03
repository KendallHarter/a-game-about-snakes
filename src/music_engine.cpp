#include "music_engine.hpp"

#include "gba.hpp"
#include "globals.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <ranges>

namespace {

struct instrument {
   // all are in 1/128 seconds
   std::int8_t max_level;
   std::int8_t sustain_level;
   std::int8_t attack_len;
   std::int8_t decay_len;
   std::int8_t release_len;
};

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
      to_ret[i] = 127 * std::sin(i * 360.0 * std::numbers::pi / 180.0 / 65536.0);
   }
   return to_ret;
}();

// Having this be a lookup rather than calculating makes the sound not corrupt (for some reason)
// This could be a smaller lookup table, but it's probably not worth the effort to do so
// (I'm still not sure exactly how the step sizes work and it would involve changing that calculation)
constexpr std::array<std::int8_t, 65536> square_values = []() {
   std::array<std::int8_t, 65536> to_ret;
   for (int i = 0; i < 65536; ++i) {
      to_ret[i] = sin_values[i] >= 0 ? 127 : -127;
   }
   return to_ret;
}();

std::array<std::int8_t, 256> music_buffer;
const song_data* current_song;

constexpr instrument test_instr{
   .max_level = 127, .sustain_level = 127, .attack_len = 4, .decay_len = 0, .release_len = 0};

song_playback_data play_info;

bool audio_is_muted = false;

} // end anonymous namespace

void init_music_engine() noexcept
{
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
   gba::enable_interrupts(gba::interrupt_flag::timer_1_overflow);
}

void set_current_song(const song_data* song) noexcept
{
   current_song = song;
   play_info.reset();
}

void step_interrupt_music() noexcept
{
   using namespace gba::dma_opt;

   if (current_song && !audio_is_muted) {
      // Write audio based on music
      std::array<std::uint16_t, 4> step_size{{0, 0, 0, 0}};
      std::array<std::int8_t, 4> volumes{{0, 0, 0, 0}};

      for (int i = 0; i < std::ssize(play_info.track_info); ++i) {
         auto& track_data = play_info.track_info[i];
         const auto& track = current_song->tracks[i];
         const auto& cur_note = track->notes[track_data.current_note];
         track_data.current_len += 1;
         // Calculate volume
         // We shouldn't need the decay or release sections but commenting them out causes audio corruption???
         // GBA audio is painful
         // clang-format off

         #pragma GCC diagnostic push
         #pragma GCC diagnostic ignored "-Wdiv-by-zero"
         // clang-format on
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
            volumes[i]
               = test_instr.sustain_level - (release_progress * test_instr.sustain_level) / test_instr.release_len;
         }
         else {
            // Otherwise we're at sustain
            volumes[i] = test_instr.sustain_level;
         }
         // clang-format off
         #pragma GCC diagnostic pop
         // clang-format on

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
            // wave_loc %= 65536;
            const std::int8_t wave_val = square_values[wave_loc];
            write_value += volumes[i] * wave_val / 4 / 128;
         }

         s = write_value;
      }
   }
   else {
      std::ranges::fill(music_buffer, 0);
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

void mute_audio() noexcept { audio_is_muted = true; }

void unmute_audio() noexcept { audio_is_muted = false; }
