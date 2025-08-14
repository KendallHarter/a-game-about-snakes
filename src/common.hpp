#ifndef COMMON_HPP
#define COMMON_HPP

#include "gba.hpp"

#include "generated/font_width.hpp"

#include "common_classes.hpp"
#include "constants.hpp"
#include "learn_lists.hpp"

#include <array>
#include <span>
#include <variant>

enum struct [[nodiscard]] should_reset {
   yes,
   no
};

void disable_screen() noexcept;
void disable_all_sprites() noexcept;
void wait_one_frame() noexcept;
void copy_screen(const std::uint16_t (&screen)[600], gba::bg_opt::screen_base_block loc) noexcept;
void clear_screen(gba::bg_opt::screen_base_block loc) noexcept;
void draw_text_box(gba::bg_opt::screen_base_block loc, int x, int y, int width, int height) noexcept;
void do_game_over() noexcept;
void display_bitmap(const std::uint32_t (&bitmap)[19200]) noexcept;
void display_256_color_bitmap(const std::uint32_t (&bitmap)[9600], const std::uint16_t (&palette)[256]);
void write_at(gba::bg_opt::screen_base_block loc, char8_t c, int x, int y) noexcept;
void write_at(gba::bg_opt::screen_base_block loc, const char8_t* c, int start_x, int start_y) noexcept;
// Displays n characters of c at the specified location; ignores \0 characters when printing
void write_at_n(gba::bg_opt::screen_base_block loc, const char8_t* c, int n, int start_x, int start_y) noexcept;

template<std::size_t N>
void write_at(gba::bg_opt::screen_base_block loc, std::span<const char8_t, N> c, int start_x, int start_y)
{
   if constexpr (N == 1) {
      write_at(loc, c[0], start_x, start_y);
   }
   else {
      write_at_n(loc, c.data(), c.size(), start_x, start_y);
   }
}

template<std::size_t N>
void write_at(gba::bg_opt::screen_base_block loc, const char8_t (&c)[N], int start_x, int start_y) noexcept
{
   write_at(loc, std::span<const char8_t, N - 1>{c}, start_x, start_y);
}

template<std::size_t N>
void write_at(gba::bg_opt::screen_base_block loc, const std::array<char8_t, N>& c, int start_x, int start_y) noexcept
{
   write_at(loc, std::span<const char8_t, N>{c}, start_x, start_y);
}

inline constexpr int u8strlen(const char8_t* str) noexcept
{
   int len = 0;
   while (str[len] != '\0') {
      len += 1;
   }
   return len;
}

inline constexpr std::span<const char8_t> make_span(const char8_t* str) noexcept
{
   return std::span{str, static_cast<std::size_t>(u8strlen(str))};
}

void init_font() noexcept;

enum struct menu_back_out {
   allowed,
   forbidden
};

namespace menu_choice {

inline constexpr auto callback_exited = -3;
inline constexpr auto b_pressed = -2;
inline constexpr auto soft_reset_pressed = -1;

} // end namespace menu_choice

enum struct [[nodiscard]] should_exit {
   yes,
   no
};

/// Callback for when a selection changes for do_menu/do_selection.
///
/// The parameter is the menu choice
using selection_callback = should_exit (*)(std::int8_t);

/// Performs a y-aligned selection, effectively the same as do_menu but does not draw the options.
int do_selection(
   gba::bg_opt::screen_base_block loc,
   int x,
   int y,
   menu_back_out back_out_option,
   int num_choices,
   std::int8_t* cursor_loc,
   int y_multiplier,
   selection_callback callback = nullptr) noexcept;

/// Does a menu at the specified location.  Does _not_ draw the text box automatically.
///
/// @returns The selected menu item, or b_pressed/soft_reset_pressed
/// @pre Text graphics are loaded at bg tiles 0-127
/// @param cursor_loc A pointer to save cursor memory to/the default location, or nullptr to not save a location and
/// have it default to zero
int do_menu(
   gba::bg_opt::screen_base_block loc,
   int x,
   int y,
   menu_back_out back_out_option,
   std::span<const char8_t* const> options,
   std::int8_t* cursor_loc,
   selection_callback callback = nullptr) noexcept;

enum struct file_must_exist {
   yes,
   no
};

/// Performs a save file selection
///
/// @pre Text graphics are loaded at bg tiles 0-127
/// @param must_exist If the selected file must already exist
int select_save_file(file_must_exist must_exist) noexcept;

struct soft_reset_pressed {};
using naming_screen_result = std::variant<soft_reset_pressed, std::array<char8_t, max_name_len>>;

/// @brief Does a naming screen
/// @param prompt Prompt to display
/// @param max_length The maximum name length allowed
/// @return Either soft_reset_pressed if soft reset was pressed or the name that was entered
naming_screen_result do_naming_screen(const char8_t* prompt, int max_length) noexcept;

/// @brief Writes an unsigned number to a buffer.
/// Assumes that the number is at most buffer length digits long.
/// @param number The number to convert
/// @param buffer The buffer to write to
/// @param lead_char The leading character to write before any character occurs
std::span<const char8_t> write_num_to_buffer(unsigned number, std::span<char8_t> buffer, char8_t lead_char) noexcept;

/// @brief Writes a space led attack_defense_mult to an array and returns it
///
/// The max length is seven:
///    1 from -
///    2 from the max integer, 15
///    1 from .
///    3 from the longest decimal, .125
std::array<char8_t, 7> attack_defense_mult_to_char(attack_defense_mult multiplier) noexcept;

/// @brief Writes a space led speed_mult to an array and returns it
///
/// The max length is 5
///    1 from the max integer 3
///    1 from .
///    3 from the longest decimal, .125
std::array<char8_t, 5> speed_mult_to_char(speed_mult multiplier) noexcept;

/// @brief Writes a space led hit_evade_mult to an array and returns it
///
/// The max length is the same as the attack_defense_mult
inline std::array<char8_t, 7> hit_evade_mult_to_char(hit_evade_mult multiplier) noexcept
{
   return attack_defense_mult_to_char(attack_defense_mult{attack_defense_mult::from_raw, multiplier.value_});
}

/// @brief Displays item names and quantities at the given location
void display_items(
   gba::bg_opt::screen_base_block loc,
   int x,
   int y,
   const std::array<std::int8_t, std::size(item_skills)>& item_counts) noexcept;

/// @brief Writes skill multiplier information to the specified location
void write_skill_mults(
   gba::bg_opt::screen_base_block screen_loc, int x_loc, int start_y_loc, skill_indexes index) noexcept;

/// @brief Writes secondary skill information to the specified location
void write_skill_secondary(
   gba::bg_opt::screen_base_block screen_loc, int x_loc, int start_y_loc, skill_indexes index) noexcept;

/// @brief Returns the pixel width of a variable width string
constexpr std::size_t varwidth_pixel_width(std::span<const char8_t> text) noexcept
{
   std::size_t len = 0;
   for (const auto& c : text) {
      len += font_widths[c];
   }
   return len;
}

template<typename... T>
struct overload_set : T... {
   using T::operator()...;
};

template<typename T>
struct on_scope_exit {
   ~on_scope_exit() { func(); }

   [[no_unique_address]] T func;
};

#endif // COMMON_HPP
