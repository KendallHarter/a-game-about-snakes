#ifndef COMMON_HPP
#define COMMON_HPP

#include "gba.hpp"

void disable_all_sprites() noexcept;
void wait_one_frame() noexcept;
void copy_screen(const std::uint16_t (&screen)[600], gba::bg_opt::screen_base_block loc) noexcept;
void clear_screen(gba::bg_opt::screen_base_block loc) noexcept;
void draw_text_box(gba::bg_opt::screen_base_block loc, int x, int y, int width, int height) noexcept;
void do_game_over() noexcept;
void display_bitmap(const uint32_t (&bitmap)[19200]) noexcept;

template<typename... T>
struct overload_set : T... {
   using T::operator()...;
};

#endif // COMMON_HPP
