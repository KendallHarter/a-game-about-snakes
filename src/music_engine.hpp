#ifndef MUSIC_ENGINE_HPP
#define MUSIC_ENGINE_HPP

#include "common_classes.hpp"

// TODO: Allow song playing information to be saved/restored so that music doesn't always reset

void init_music_engine() noexcept;

/// @brief Sets the current song (pass nullptr to mute music)
void set_current_song(const song_data* song) noexcept;

/// @brief Steps the music engine (during an interrupt)
void step_interrupt_music() noexcept;

void mute_audio() noexcept;
void unmute_audio() noexcept;

#endif // MUSIC_ENGINE_HPP
