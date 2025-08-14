#include "common.hpp"

#include "constants.hpp"
#include "globals.hpp"
#include "save_data.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/file_select.hpp"
#include "generated/font.hpp"
#include "generated/game_over.hpp"
#include "generated/game_over_palette.hpp"
#include "generated/naming_screen.hpp"

#include <iterator>
#include <ranges>
#include <string_view>

void disable_screen() noexcept { gba::lcd.set_options(gba::lcd_options{}.set(gba::lcd_opt::forced_blank::on)); }

void disable_all_sprites() noexcept
{
   for (int i = 0; i < 128; ++i) {
      using namespace gba::obj_opt;
      gba::obj{i}.set_attr0(gba::obj_attr0_options{}.set(display::disable).set(rot_scale::disable));
   }
}

void wait_one_frame() noexcept
{
   // advance the PRNG here to have more randomness
   // can't do it during VBlank interrupts because it's too computationally heavy
   while (gba::in_vblank()) {
      global_prng.discard(1);
   }
   while (!gba::in_vblank()) {}
}

void copy_screen(const std::uint16_t (&screen)[600], gba::bg_opt::screen_base_block loc) noexcept
{
   for (int y = 0; y < screen_height / 8; ++y) {
      const auto start = std::begin(screen) + y * (screen_width / 8);
      const auto offset = screen_width / 8;
      const auto bg_offset = y * 32;
      gba::dma3_copy(start, start + offset, gba::bg_screen_loc16(loc) + bg_offset);
   }
};

void clear_screen(gba::bg_opt::screen_base_block loc) noexcept
{
   const auto start = gba::bg_screen_loc32(loc);
   const auto size = (256 / 8) * (256 / 8) / 2;
   std::fill(start, start + size, 0);
};

void draw_text_box(gba::bg_opt::screen_base_block loc, int x, int y, int width, int height) noexcept
{
   // This is ugly, but it works
   const auto text_loc = gba::bg_screen_loc16(loc);

   // draw top of text box
   text_loc[x + y * 32] = message_box::top_left;
   for (int x_off = 0; x_off < width - 2; ++x_off) {
      text_loc[x + y * 32 + 1 + x_off] = message_box::top_middle;
   }
   text_loc[x + y * 32 + width - 1] = message_box::top_right;

   // draw the middle of the box
   for (int y_off = 0; y_off < height - 2; ++y_off) {
      text_loc[x + (y + 1 + y_off) * 32] = message_box::side_left;
      for (int x_off = 0; x_off < width - 2; ++x_off) {
         text_loc[x + (y + 1 + y_off) * 32 + 1 + x_off] = ' ';
      }
      text_loc[x + (y + 1 + y_off) * 32 + width - 1] = message_box::side_right;
   }

   // draw the bottom of the box
   text_loc[x + (y + height - 1) * 32] = message_box::bottom_left;
   for (int x_off = 0; x_off < width - 2; ++x_off) {
      text_loc[x + (y + height - 1) * 32 + 1 + x_off] = message_box::bottom_middle;
   }
   text_loc[x + (y + height - 1) * 32 + width - 1] = message_box::bottom_right;
}

void display_bitmap(const uint32_t (&bitmap)[19200]) noexcept
{
   while (!gba::in_vblank()) {}
   // gba::lcd.set_options(gba::lcd_options{}.set(gba::lcd_opt::forced_blank::on));
   disable_all_sprites();
   gba::dma3_copy(std::begin(bitmap), std::end(bitmap), gba::bg_char_tile_loc32(0));
   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(
         gba::lcd_options{}.set(bg_mode::mode_3).set(display_bg2::on).set(display_obj::on).set(forced_blank::off));
      // We don't need to worry about the scroll because mode 3 ignores it
   }
}

void display_256_color_bitmap(const std::uint32_t (&bitmap)[9600], const std::uint16_t (&palette)[256])
{
   while (!gba::in_vblank()) {}
   disable_all_sprites();
   gba::dma3_copy(std::begin(bitmap), std::end(bitmap), gba::bg_char_tile_loc32(0));
   gba::dma3_copy(std::begin(palette), std::end(palette), gba::bg_palette_addr16(0));
   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(
         gba::lcd_options{}.set(bg_mode::mode_4).set(display_bg2::on).set(display_obj::on).set(forced_blank::off));
      // We don't need to worry about the scroll because mode 4 ignores it
   }
}

void do_game_over() noexcept
{
   display_256_color_bitmap(bitmap_game_over, palette_game_over);
   gba::keypad_status keypad;
   // update keypad twice so a_pressed is always false to start with
   keypad.update();
   keypad.update();
   // Returning here should always return to the title (unless something weird happens)
   // so can just return if the soft reset keys are held
   while (!keypad.a_pressed() && !keypad.soft_reset_buttons_held()) {
      keypad.update();
   }
}

void write_at(gba::bg_opt::screen_base_block loc, char8_t c, int x, int y) noexcept
{
   gba::bg_screen_loc16(loc)[x + y * 32] = static_cast<char>(c);
}

void write_at(gba::bg_opt::screen_base_block loc, const char8_t* c, int start_x, int start_y) noexcept
{
   auto x = start_x;
   auto y = start_y;
   for (int i = 0; c[i] != u8'\0'; ++i) {
      if (c[i] == u8'\n') {
         x = start_x;
         y += 1;
      }
      else {
         gba::bg_screen_loc16(loc)[x + y * 32] = static_cast<char>(c[i]);
         x += 1;
      }
   }
}

void write_at_n(gba::bg_opt::screen_base_block loc, const char8_t* c, int n, int start_x, int start_y) noexcept
{
   auto x = start_x;
   auto y = start_y;
   for (int i = 0; i < n; ++i) {
      if (c[i] == u8'\n') {
         x = start_x;
         y += 1;
      }
      else if (c[i] == u8'\0') {
         continue;
      }
      else {
         gba::bg_screen_loc16(loc)[x + y * 32] = static_cast<char>(c[i]);
         x += 1;
      }
   }
}

void init_font() noexcept
{
   gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::bg_palette_addr32(0));
   gba::dma3_copy(std::begin(bg_pal0::font), std::end(bg_pal0::font), gba::bg_char_tile_loc32(0));
}

int do_selection(
   gba::bg_opt::screen_base_block loc,
   int x,
   int y,
   menu_back_out back_out_option,
   int num_choices,
   std::int8_t* cursor_loc,
   int y_multiplier,
   selection_callback callback) noexcept
{
   gba::keypad_status keypad;
   keypad.update();
   keypad.update();
   std::int8_t choice_if_not_provided = 0;
   if (!cursor_loc) {
      cursor_loc = &choice_if_not_provided;
   }
   gba::bg_screen_loc16(loc)[x + y * 32 + *cursor_loc * 32 * y_multiplier] = arrow_with_background;
   while (true) {
      if (callback) {
         if (callback(*cursor_loc) == should_exit::yes) {
            return menu_choice::callback_exited;
         }
      }

      wait_one_frame();
      keypad.update();

      const auto start_choice = *cursor_loc;
      if (keypad.down_pressed()) {
         *cursor_loc += 1;
      }
      else if (keypad.up_pressed()) {
         *cursor_loc -= 1;
      }

      // loop around
      if (*cursor_loc < 0) {
         *cursor_loc = num_choices - 1;
      }
      else if (*cursor_loc >= static_cast<int>(num_choices)) {
         *cursor_loc = 0;
      }

      // erase/redraw arrow if needed
      if (*cursor_loc != start_choice) {
         gba::bg_screen_loc16(loc)[x + y * 32 + start_choice * 32 * y_multiplier] = ' ';
         gba::bg_screen_loc16(loc)[x + y * 32 + *cursor_loc * 32 * y_multiplier] = arrow_with_background;
      }

      if (keypad.a_pressed()) {
         // Draw a hollow arrow at the location, which will either be used or erased
         gba::bg_screen_loc16(loc)[x + y * 32 + *cursor_loc * 32 * y_multiplier] = arrow_hollow_background;
         return *cursor_loc;
      }
      else if (keypad.b_pressed() && back_out_option == menu_back_out::allowed) {
         return menu_choice::b_pressed;
      }
      else if (keypad.soft_reset_buttons_held()) {
         return menu_choice::soft_reset_pressed;
      }
   }
}

int do_menu(
   gba::bg_opt::screen_base_block loc,
   int x,
   int y,
   menu_back_out back_out_option,
   std::span<const char8_t* const> options,
   std::int8_t* cursor_loc,
   selection_callback callback) noexcept
{
   // Write options to start
   for (const auto&& [i, opt] : std::views::enumerate(options)) {
      write_at(loc, opt, x + 1, y + i);
   }
   return do_selection(loc, x, y, back_out_option, options.size(), cursor_loc, 1, callback);
}

int select_save_file(file_must_exist must_exist) noexcept
{
   disable_all_sprites();

   // If any file exists, load the last file used; otherwise use 0
   const int cursor_loc = []() {
      for (int i = 0; i < num_files; ++i) {
         if (load_file_header(i).exists()) {
            return load_global_data().last_save_data;
         }
      }
      return static_cast<std::int8_t>(0);
   }();

   // Make this a parameter?
   static constexpr auto loc = gba::bg_opt::screen_base_block::b58;

   // Make this an external requirement?
   {
      using namespace gba::bg_opt;
      gba::bg0.set_options(gba::bg_options{}.set(screen_size::text_256x256).set(loc).set(priority::p0));
      gba::bg0.set_scroll(0, 0);
   }
   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(gba::lcd_options{}.set(display_bg0::on).set(bg_mode::mode_0).set(forced_blank::off));
   }

   // Set the background to black
   gba::bg_palette_addr16(0)[0] = gba::make_gba_color(0x00, 0x00, 0x00);

   copy_screen(screens::file_select, loc);
   static constexpr std::pair<int, int> cursor_locs[]{{4, 5}, {19, 5}, {4, 13}, {19, 13}};
   static constexpr auto calc_offset = [](int x, int y) noexcept { return x + y * 2; };

   int x = cursor_loc & 1;
   int y = static_cast<int>(cursor_loc > 1);
   gba::keypad_status keypad;
   keypad.update();
   keypad.update();

   // Display file statistics or no data if file doesn't exist
   for (const auto&& [i, offsets] : std::views::enumerate(cursor_locs)) {
      const auto file_header = load_file_header(i);
      if (file_header.exists()) {
         // TODO: display information
         write_at_n(
            loc,
            file_header.player_one_name.data(),
            file_header.player_one_name.size(),
            offsets.first - 3,
            offsets.second + 2);
         // GBA runs at 59.7275Hz; this is equivalent to dividing by that value
         const auto seconds = file_header.frame_count * 10000 / 597275;
         const auto minutes = seconds / 60;
         const auto hours = minutes / 60;
         std::array<char8_t, 2> seconds_buf;
         write_num_to_buffer(seconds % 60, seconds_buf, u8'0');
         std::array<char8_t, 2> minutes_buf;
         write_num_to_buffer(minutes % 60, minutes_buf, u8'0');
         std::array<char8_t, 7> hours_buf;
         write_num_to_buffer(hours, hours_buf, u8' ');
         const auto time_x = offsets.first - 3;
         const auto time_y = offsets.second + 4;
         write_at_n(loc, hours_buf.data(), hours_buf.size(), time_x, time_y);
         write_at_n(loc, u8":", 1, time_x + hours_buf.size(), time_y);
         write_at_n(loc, minutes_buf.data(), minutes_buf.size(), time_x + hours_buf.size() + 1, time_y);
         write_at_n(loc, u8":", 1, time_x + hours_buf.size() + minutes_buf.size() + 1, time_y);
         write_at_n(
            loc, seconds_buf.data(), seconds_buf.size(), time_x + hours_buf.size() + minutes_buf.size() + 2, time_y);
      }
      else {
         write_at(loc, u8"(No Data)", offsets.first - 1, offsets.second + 3);
      }
   }

   const auto [init_draw_x, init_draw_y] = cursor_locs[calc_offset(x, y)];
   gba::bg_screen_loc16(loc)[init_draw_x + init_draw_y * 32] = arrow_with_background;
   while (true) {
      keypad.update();

      if (keypad.b_pressed()) {
         break;
      }
      if (keypad.soft_reset_buttons_held()) {
         return menu_choice::soft_reset_pressed;
      }
      if (keypad.a_pressed()) {
         if (must_exist == file_must_exist::no || load_file_header(calc_offset(x, y)).exists()) {
            return calc_offset(x, y);
         }
      }

      const auto start_x = x;
      const auto start_y = y;

      if (keypad.right_pressed() || keypad.left_pressed()) {
         x = (x == 0 ? 1 : 0);
      }

      if (keypad.up_pressed() || keypad.down_pressed()) {
         y = (y == 0 ? 1 : 0);
      }

      if (x != start_x || y != start_y) {
         const auto [erase_x, erase_y] = cursor_locs[calc_offset(start_x, start_y)];
         const auto [draw_x, draw_y] = cursor_locs[calc_offset(x, y)];
         gba::bg_screen_loc16(loc)[erase_x + erase_y * 32] = ' ';
         gba::bg_screen_loc16(loc)[draw_x + draw_y * 32] = arrow_with_background;
      }
   }
   return menu_choice::b_pressed;
}

naming_screen_result do_naming_screen(const char8_t* prompt, int max_length) noexcept
{
   GBA_ASSERT(max_length <= max_name_len);
   std::array<char8_t, max_name_len> to_ret;
   std::fill(to_ret.begin(), to_ret.end(), '\0');

   static constexpr auto grid_length = 14;
   static constexpr auto grid_height = 7;
   static constexpr std::array<std::array<char, grid_length>, grid_height> character_mapping = {
      {{'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N'},
       {'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '*', '+'},
       {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n'},
       {'o', 'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z', ',', '-'},
       {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '.', '/', '\\', '|'},
       {'!', '"', '#', '$', '%', '&', '\'', '(', ')', '^', '_', '`', '[', ']'},
       {'{', '}', '~', '<', '=', '>', ':', ';', '@', '?', ' ', ' ', ' ', ' '}}};

   disable_all_sprites();

   static constexpr auto loc = gba::bg_opt::screen_base_block::b58;
   {
      using namespace gba::bg_opt;
      gba::bg0.set_options(gba::bg_options{}.set(screen_size::text_256x256).set(loc).set(priority::p0));
      gba::bg0.set_scroll(0, 0);
   }
   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(gba::lcd_options{}.set(display_bg0::on).set(bg_mode::mode_0).set(forced_blank::off));
   }

   // Set the background to black
   gba::bg_palette_addr16(0)[0] = gba::make_gba_color(0x00, 0x00, 0x00);
   copy_screen(screens::naming_screen, loc);
   write_at(loc, prompt, 1, 1);
   gba::keypad_status keypad;
   keypad.update();
   keypad.update();

   static constexpr auto name_x = 1;
   static constexpr auto name_y = 3;

   static constexpr auto calc_offset = [](int x, int y) { return 1 + x * 2 + (6 + y * 2) * 32; };
   static constexpr auto calc_name_offset = [](int loc) { return name_x + loc + (name_y) * 32; };

   auto x = 0;
   auto y = 0;
   int input_loc = 0;

   gba::bg_screen_loc16(loc)[calc_offset(x, y)] = arrow_with_background;
   gba::bg_screen_loc16(loc)[calc_name_offset(0)] = '_';

   while (true) {
      keypad.update();

      if (keypad.soft_reset_buttons_held()) {
         return soft_reset_pressed{};
      }
      else if (keypad.start_pressed() && input_loc > 0) {
         return to_ret;
      }

      const auto old_x = x;
      const auto old_y = y;

      if (keypad.left_pressed()) {
         x -= 1;
         if (x < 0) {
            x = grid_length - 1;
         }
      }
      else if (keypad.right_pressed()) {
         x += 1;
         if (x >= grid_length) {
            x = 0;
         }
      }
      if (keypad.up_pressed()) {
         y -= 1;
         if (y < 0) {
            y = grid_height - 1;
         }
      }
      else if (keypad.down_pressed()) {
         y += 1;
         if (y >= grid_height) {
            y = 0;
         }
      }

      if (old_x != x || old_y != y) {
         gba::bg_screen_loc16(loc)[calc_offset(old_x, old_y)] = ' ';
         gba::bg_screen_loc16(loc)[calc_offset(x, y)] = arrow_with_background;
      }

      if (keypad.a_pressed() && input_loc < max_length) {
         to_ret[input_loc] = static_cast<char8_t>(character_mapping[y][x]);
         gba::bg_screen_loc16(loc)[calc_name_offset(input_loc)] = to_ret[input_loc];
         input_loc += 1;
         if (input_loc < max_length) {
            gba::bg_screen_loc16(loc)[calc_name_offset(input_loc)] = '_';
         }
      }
      else if (keypad.b_pressed() && input_loc > 0) {
         gba::bg_screen_loc16(loc)[calc_name_offset(input_loc)] = ' ';
         to_ret[input_loc] = u8'\0';
         input_loc -= 1;
         gba::bg_screen_loc16(loc)[calc_name_offset(input_loc)] = '_';
      }
   }
}

std::span<const char8_t> write_num_to_buffer(unsigned number, std::span<char8_t> buffer, char8_t lead_char) noexcept
{
   const int num_digits = [&]() {
      int digit_count = 0;
      for (auto number_temp = number; number_temp > 0; number_temp /= 10) {
         digit_count += 1;
      }
      return digit_count > 0 ? digit_count : 1;
   }();
   for (auto&& [i, digit] : std::views::enumerate(std::views::reverse(buffer))) {
      const auto value = number % 10;
      if (i < num_digits) {
         digit = u8'0' + value;
      }
      else {
         digit = lead_char;
      }
      number /= 10;
   }
   const auto offset = std::min(static_cast<int>(std::ssize(buffer)), num_digits);
   return {buffer.end() - offset, buffer.end()};
}

std::array<char8_t, 7> attack_defense_mult_to_char(attack_defense_mult multiplier) noexcept
{
   // Instead of converting to decimal and stuff, just do a quick lookup
   static constexpr const char8_t* decimal_part[]{u8"", u8"125", u8"25", u8"375", u8"5", u8"625", u8"75", u8"875"};
   // There's maybe a better way to do this?
   static constexpr std::size_t lens[]{
      u8strlen(decimal_part[0]),
      u8strlen(decimal_part[1]),
      u8strlen(decimal_part[2]),
      u8strlen(decimal_part[3]),
      u8strlen(decimal_part[4]),
      u8strlen(decimal_part[5]),
      u8strlen(decimal_part[6]),
      u8strlen(decimal_part[7])};
   std::array<char8_t, 7> to_ret;
   std::ranges::fill(to_ret, u8' ');
   int write_loc = 6;
   const auto fraction = multiplier.fraction_part_as_abs_int();
   if (fraction > 0) {
      std::copy(
         decimal_part[fraction],
         decimal_part[fraction] + lens[fraction],
         to_ret.data() + to_ret.size() - lens[fraction]);
      write_loc -= lens[fraction];
      to_ret[write_loc] = u8'.';
      write_loc -= 1;
   }
   write_num_to_buffer(
      static_cast<unsigned>(multiplier.int_part_as_abs_int()),
      {to_ret.begin() + 1, to_ret.begin() + write_loc + 1},
      ' ');
   // There's probably a better way of doing this, but this works
   if (multiplier.is_negative()) {
      int loc = std::ssize(to_ret) - 1;
      while (to_ret[loc] != u8' ') {
         loc -= 1;
      }
      to_ret[loc] = u8'-';
   }
   return to_ret;
}

std::array<char8_t, 5> speed_mult_to_char(speed_mult multiplier) noexcept
{
   // Since the fraction number matches, we can just reuse the attack_defense_mult function
   const auto raw_str = attack_defense_mult_to_char({attack_defense_mult::from_raw, multiplier.value_});
   std::array<char8_t, 5> to_ret;
   std::ranges::copy(raw_str | std::views::drop(2), to_ret.begin());
   return to_ret;
}

void display_items(
   gba::bg_opt::screen_base_block loc,
   int x,
   int y,
   const std::array<std::int8_t, std::size(item_skills)>& item_counts) noexcept
{
   static constexpr std::array item_opt = []() {
      std::array<const char8_t*, std::size(item_skills)> to_ret;
      for (const auto&& [i, index] : std::views::enumerate(item_skills)) {
         to_ret[i] = skills[std::to_underlying(index)].name;
      }
      return to_ret;
   }();
   // draw item quantities
   for (const auto&& [i, count] : std::views::enumerate(item_counts)) {
      // hardcode buffer length (TODO: Don't do this?)
      std::array<char8_t, 2> buf;
      write_num_to_buffer(static_cast<unsigned>(count), buf, ' ');
      write_at(loc, buf, x, y + i);
   }
   // draw item options
   for (const auto&& [i, opt] : std::views::enumerate(item_opt)) {
      write_at(loc, 'x', x + 2, y + i);
      write_at(loc, opt, x + 4, y + i);
   }
}

void write_skill_mults(
   gba::bg_opt::screen_base_block screen_loc, int x_loc, int start_y_loc, skill_indexes index) noexcept
{
   const auto& skill = skills[std::to_underlying(index)];
   for (const auto&& [i, mult] : std::views::enumerate(std::array{skill.attack_multiplier, skill.defense_multiplier})) {
      const auto str = attack_defense_mult_to_char(mult);
      write_at(screen_loc, str, x_loc, start_y_loc + i);
   }
   for (const auto&& [i, mult] : std::views::enumerate(std::array{skill.hit_multiplier, skill.evade_multiplier})) {
      const auto str = hit_evade_mult_to_char(mult);
      write_at(screen_loc, str, x_loc, start_y_loc + 2 + i);
   }
   const auto str = speed_mult_to_char(skill.speed_multiplier());
   write_at(screen_loc, str, x_loc + 2, start_y_loc + 4);
   buffer_for_unsigned_num<decltype(skill.mp_cost)> buf;
   write_num_to_buffer(skill.mp_cost, buf, u8' ');
   write_at(screen_loc, buf, x_loc + 2, start_y_loc + 5);
}

void write_skill_secondary(
   gba::bg_opt::screen_base_block screen_loc, int x_loc, int start_y_loc, skill_indexes index) noexcept
{
   const auto& skill = skills[std::to_underlying(index)];
   const char8_t* const target = [&]() {
      switch (skill.targetting_type) {
      case target_type::all: return u8"All";
      case target_type::party: return u8"Party";
      case target_type::self: return u8"Self";
      case target_type::single: return u8"Single";
      }
      std::unreachable();
   }();
   write_at(screen_loc, target, x_loc - 4, start_y_loc + 1);
   static constexpr auto stat_to_str = [](stat s) -> std::span<const char8_t> {
      using namespace std::string_view_literals;
      switch (s) {
      case stat::cur_hp: return u8"  HP"sv;
      case stat::cur_mp: return u8"  MP"sv;
      case stat::max_hp: return u8"M HP"sv;
      case stat::max_mp: return u8"M MP"sv;
      case stat::attack: return u8" Atk"sv;
      case stat::defense: return u8" Def"sv;
      case stat::m_attack: return u8"MAtk"sv;
      case stat::m_defense: return u8"MDef"sv;
      case stat::evasion: return u8" Eva"sv;
      case stat::accuracy: return u8" Acc"sv;
      case stat::speed: return u8" Spd"sv;
      }
      std::unreachable();
   };
   write_at(screen_loc, stat_to_str(skill.attack_stat()), x_loc, start_y_loc + 2);
   write_at(screen_loc, stat_to_str(skill.defense_stat()), x_loc, start_y_loc + 3);
   buffer_for_unsigned_num<std::remove_reference_t<decltype(skill.exp_cost)>> exp_buf;
   write_num_to_buffer(skill.exp_cost, exp_buf, u8' ');
   write_at(screen_loc, exp_buf, x_loc - 1, start_y_loc + 5);
}
