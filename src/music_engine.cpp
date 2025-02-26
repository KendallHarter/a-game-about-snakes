#include "music_engine.hpp"

#include "fixed_point.hpp"
#include "gba.hpp"
#include "globals.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <ranges>

#include "generated/test_sound.hpp"

namespace {

struct track_playback_data {
   std::uint16_t current_len = 0;
   std::uint16_t current_note = 0;
   std::uint32_t wave_loc = 0;

   void reset() noexcept
   {
      current_len = 0;
      current_note = 0;
      wave_loc = 0;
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

std::array<std::int8_t, 256> music_buffer;
const song_data* current_song;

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

   // Trigger the interrupt every sizeof(music_buffer) overflows of timer 0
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
   if (current_song && !audio_is_muted) {
      // Write audio based on music
      std::array<std::uint32_t, 4> step_size;
      std::array<bool, 4> is_playing;

      for (int i = 0; i < std::ssize(play_info.track_info); ++i) {
         auto& track_data = play_info.track_info[i];
         const auto& track = current_song->tracks[i];
         const auto& cur_note = track->notes[track_data.current_note];
         track_data.current_len += 1;

         if (cur_note.is_rest()) {
            is_playing[i] = false;
         }
         else {
            is_playing[i] = true;
         }

         step_size[i] = samples::test_sound::step_sizes[cur_note.index];

         if (track_data.current_len == cur_note.length) {
            // End of the note; step to next note
            if (track_data.current_note == track->num_notes - 1) {
               track_data.current_note = track->loop_point;
            }
            else {
               track_data.current_note += 1;
            }
            // Reset to start of sample when new note is played
            track_data.wave_loc = 0;
            track_data.current_len = 0;
         }
      }

      for (auto& s : music_buffer) {
         std::int8_t write_value = 0;
         for (int i = 0; i < std::ssize(step_size); ++i) {
            if (is_playing[i]) {
               auto& wave_loc = play_info.track_info[i].wave_loc;
               wave_loc += step_size[i];
               if (wave_loc >= samples::test_sound::end_loop) {
                  wave_loc -= (samples::test_sound::end_loop - samples::test_sound::start_loop);
               }
               write_value += samples::test_sound::data[wave_loc >> 12] / 4;
            }
         }

         s = write_value;
      }
   }
   else {
      std::ranges::fill(music_buffer, 0);
   }

   // Reset the sound
   using namespace gba::dma_opt;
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
