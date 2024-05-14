#ifndef COMMON_HPP
#define COMMON_HPP

#include "gba.hpp"

#include "constants.hpp"

#include <array>
#include <span>
#include <variant>

void disable_all_sprites() noexcept;
void wait_one_frame() noexcept;
void copy_screen(const std::uint16_t (&screen)[600], gba::bg_opt::screen_base_block loc) noexcept;
void clear_screen(gba::bg_opt::screen_base_block loc) noexcept;
void draw_text_box(gba::bg_opt::screen_base_block loc, int x, int y, int width, int height) noexcept;
void do_game_over() noexcept;
void display_bitmap(const uint32_t (&bitmap)[19200]) noexcept;
void write_at(gba::bg_opt::screen_base_block loc, const char8_t* c, int start_x, int start_y) noexcept;
void write_at_n(gba::bg_opt::screen_base_block loc, const char8_t* c, int n, int start_x, int start_y) noexcept;
void init_font() noexcept;

enum struct menu_back_out {
   allowed,
   forbidden
};

enum struct menu_choice {
   b_pressed = -2,
   soft_reset_pressed = -1,
};

/// Does a menu at the specified location.  Does _not_ draw the text box automatically.
///
/// @returns The selected menu item as a menu_choice, or b_pressed/soft_reset_pressed if appropriate
/// @pre Text graphics are loaded at bg tiles 0-127
/// @param cursor_loc A pointer to save cursor memory to/the default location, or nullptr to not save a location and
/// have it default to zero
menu_choice do_menu(
   gba::bg_opt::screen_base_block loc,
   int x,
   int y,
   menu_back_out back_out_option,
   std::span<const char8_t* const> options,
   int* cursor_loc) noexcept;

inline constexpr int u8strlen(const char8_t* str) noexcept
{
   int len = 0;
   while (str[len] != '\0') {
      ++len;
   }
   return len;
}

enum struct file_must_exist {
   yes,
   no
};

/// Performs a save file selection
///
/// @pre Text graphics are loaded at bg tiles 0-127
/// @param must_exist If the selected file must already exist
/// @param cursor_loc A pointer to save cursor memory to/the default location, or nullptr to default to the first file
menu_choice select_save_file(file_must_exist must_exist, int* cursor_loc) noexcept;

struct soft_reset_pressed {};
using naming_screen_result = std::variant<soft_reset_pressed, std::array<char8_t, max_name_len>>;

/// @brief Does a naming screen
/// @param prompt Prompt to display
/// @param max_length The maximum name length allowed
/// @return Either soft_reset_pressed if soft reset was pressed or the name that was entered
naming_screen_result do_naming_screen(const char8_t* prompt, int max_length) noexcept;

template<typename... T>
struct overload_set : T... {
   using T::operator()...;
};

#endif // COMMON_HPP
