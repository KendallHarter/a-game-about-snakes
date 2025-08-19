#include "gba.hpp"

#include "common.hpp"
#include "constants.hpp"
#include "font.hpp"
#include "globals.hpp"
#include "map_and_events.hpp"
#include "music_engine.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/font.hpp"
#include "generated/legal_text.hpp"
#include "generated/snake_walk.hpp"
#include "generated/test_map.hpp"
#include "generated/title.hpp"
#include "generated/title_palette.hpp"
#include "generated/title_song.hpp"

namespace {

// Returns one-past the last sprite object used
int display_sprite_text(int x, int y, int base_obj, const char8_t* to_display) noexcept
{
   int i = 0;
   for (; to_display[i] != u8'\0'; ++i) {
      {
         using namespace gba::obj_opt;
         const auto char_obj = gba::obj{base_obj + i};
         char_obj.set_y_and_attr0(
            y,
            gba::obj_attr0_options{}
               .set(display::enable)
               .set(shape::square)
               .set(colors_pal::c16_p16)
               .set(mode::normal)
               .set(rot_scale::disable));
         char_obj.set_x_and_attr1(
            x + i * 8, gba::obj_attr1_options{}.set(size::s8x8).set(vflip::disable).set(hflip::disable));
         // BG3 obj tiles start at 512
         char_obj.set_tile_and_attr2(
            512 + to_display[i], gba::obj_attr2_options{}.set(palette_num::p0).set(priority::p0));
      }
   }
   return i + base_obj;
}

void interrupt_handler() noexcept
{
   const auto interrupts = gba::get_occurred_interrupts();
   if (interrupts & gba::interrupt_flag::timer_1_overflow) {
      step_interrupt_music();
      gba::acknowledge_interrupts(gba::interrupt_flag::timer_1_overflow);
   }
   if (interrupts & gba::interrupt_flag::lcd_v_blank) {
      current_data.frame_count += 1;
      gba::acknowledge_interrupts(gba::interrupt_flag::lcd_v_blank);
   }
}

void show_legal_info(gba::keypad_status& keypad) noexcept
{
   {
      using namespace gba::bg_opt;
      gba::bg0.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(gba::bg_opt::screen_base_block::b58).set(priority::p0));
      gba::bg0.set_scroll(0, 0);
   }
   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(
         gba::lcd_options{}
            .set(display_bg0::on)
            .set(display_bg1::off)
            .set(display_bg2::off)
            .set(display_bg3::off)
            .set(display_obj::off)
            .set(bg_mode::mode_0)
            .set(forced_blank::off)
            .set(obj_char_mapping::one_dimensional));
   }
   const auto start_bg_tile = gba::bg_screen_loc16(gba::bg_opt::screen_base_block::b58);
   for (int y = 0; y < 2; ++y) {
      std::ranges::fill(start_bg_tile + y * 32, start_bg_tile + y * 32 + 30, 0);
   }
   for (int y = 2; y < screen_tile_height; ++y) {
      std::ranges::iota(start_bg_tile + y * 32, start_bg_tile + y * 32 + 30, 128 + (y - 2) * 30);
   }
   using namespace std::string_view_literals;
   init_font();
   gba::bg_palette_addr16(0)[0] = gba::make_gba_color(0xFF, 0xFF, 0xFF);
   const auto print_page_n = [&](int n) {
      // Clear out old text
      for (std::size_t i = 128; i < 128 + 256 / 8 * 256 / 8; ++i) {
         for (std::size_t j = 0; j < 8; ++j) {
            gba::bg_char_tile_loc32(i)[j] = 0;
         }
      }
      // Write new text
      write_at(gba::bg_opt::screen_base_block::b58, u8"Page:", 0, 0);
      buffer_for_unsigned_num<std::uint8_t> buf;
      const auto res = write_num_to_buffer(1 + n, buf, u8'\0');
      write_at(gba::bg_opt::screen_base_block::b58, res, 6, 0);
      write_at(gba::bg_opt::screen_base_block::b58, u8'/', 6 + res.size(), 0);
      write_num_to_buffer(std::size(legal_texts), buf, u8'\0');
      write_at(gba::bg_opt::screen_base_block::b58, buf, 7 + res.size(), 0);
      // Write line
      for (int i = 0; i < screen_tile_width; ++i) {
         write_at(gba::bg_opt::screen_base_block::b58, u8'\x7F', i, 1);
      }
      for (const auto&& [i, text] : std::views::enumerate(legal_texts[n])) {
         write_text(gba::bg_char_tile_loc32(128 + i * 30), 0, text);
      }
   };
   print_page_n(0);
   int cur_sel = 0;
   while (!keypad.a_pressed() && !keypad.b_pressed()) {
      keypad.update();
      const auto start_sel = cur_sel;
      if (keypad.left_pressed() || keypad.up_pressed()) {
         cur_sel -= 1;
      }
      else if (keypad.right_pressed() || keypad.down_pressed()) {
         cur_sel += 1;
      }
      cur_sel = std::clamp(cur_sel, 0, static_cast<int>(std::ssize(legal_texts)) - 1);
      if (cur_sel != start_sel) {
         print_page_n(cur_sel);
      }
   }
}

} // end anonymous namespace

int main()
{
   bool music_is_muted = false;
   gba::set_fast_mode();
   gba::set_interrupt_handler(interrupt_handler);
   gba::master_enable_interrupts();
   gba::enable_vblank_interrupts();
   gba::enable_interrupts(gba::interrupt_flag::lcd_v_blank);
   init_music_engine();
   set_current_song(&title_song::song);
   while (true) {
      display_256_color_bitmap(bitmap_title, palette_title);
      // Copy font to objects for displaying options
      gba::dma3_copy(
         std::begin(bg_pal0::font), std::end(bg_pal0::font), gba::base_obj_tile_addr32(gba::lcd_opt::bg_mode::mode_3));
      gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::obj_palette_addr32(0));

      // TODO: Automate the version number with Git tags?
      const auto start_obj = display_sprite_text(screen_width - 8 * 4, screen_height - 8, 0, u8"v1.1");
      const auto continue_obj = display_sprite_text(80, 105, start_obj, u8"Begin game");
      const auto quick_load_obj = display_sprite_text(80, 113, continue_obj, u8"Load game");
      // Since displaying "Quick load" is conditional, do this hackish thing instead
      const auto arrow_obj_num = quick_load_obj + 10;
      if (backup_data.exists()) {
         display_sprite_text(80, 121, quick_load_obj, u8"Quick load");
      }
      // \x04 is the arrow
      const auto legal_obj = display_sprite_text(72, 110, arrow_obj_num, u8"\x04");
      const auto copyright_obj = display_sprite_text(0, 160 - 8, legal_obj, u8"L=Legal/Acknowledgements");
      const auto mute_obj = display_sprite_text(50, 160 - 24, copyright_obj, u8"(c)Kendall Harter");
      display_sprite_text(0, 160 - 16, mute_obj, u8"R=Mute music");

      const gba::obj arrow_obj{arrow_obj_num};

      // We can't use the menu function because the text is sprite based
      const bool save_data_exists = []() {
         for (int i = 0; i < num_files; ++i) {
            if (load_file_header(i).exists()) {
               return true;
            }
         }
         return false;
      }();
      auto selection = backup_data.exists() ? 2 : static_cast<int>(save_data_exists);
      const auto max_selection = backup_data.exists() ? 2 : 1;

      gba::keypad_status keypad;
      keypad.update();
      keypad.update();
      bool reset = false;
      while (!keypad.a_pressed()) {
         keypad.update();
         if (keypad.down_pressed()) {
            selection += 1;
         }
         else if (keypad.up_pressed()) {
            selection -= 1;
         }
         else if (keypad.l_pressed()) {
            show_legal_info(keypad);
            reset = true;
            break;
         }
         else if (keypad.r_pressed()) {
            if (music_is_muted) {
               unmute_audio();
            }
            else {
               mute_audio();
            }
            music_is_muted = !music_is_muted;
         }

         selection = std::clamp(0, selection, max_selection);
         arrow_obj.set_y(105 + selection * 8);
      }

      if (reset) {
         continue;
      }

      init_font();
      auto map_result = [&]() noexcept -> map_engine::run_map_result {
         if (selection == 0) {
            current_data.reset();
            current_data.player_stats = starting_player_stats;
            static constexpr const char8_t* prompts[]{
               u8"Name a green snake",
               u8"Next, name a yellow snake",
               u8"Then, name a red snake",
               u8"Finally, name a blue snake"};
            bool soft_reset = false;
            for (auto&& [write_to, prompt] : std::views::zip(current_data.player_names, prompts)) {
               const auto result = do_naming_screen(prompt, max_name_len);
               if (std::holds_alternative<soft_reset_pressed>(result)) {
                  return map_engine::result_return_to_title{};
               }
               write_to = *std::get_if<std::array<char8_t, max_name_len>>(&result);
            }
            if (!soft_reset) {
               map_engine::init();
               return map_engine::run_map(
                  map_engine::load_map{144, 344, events::map_names::test_map, 0, animations::walk_up_idle});
            }
         }
         else if (selection == 1) {
            const auto selection = select_save_file(file_must_exist::yes);
            if (selection != menu_choice::b_pressed && selection != menu_choice::soft_reset_pressed) {
               current_data = load_save_file(selection);
               map_engine::init();
               return map_engine::run_map(map_engine::load_from_save{&current_data});
            }
         }
         else if (selection == 2) {
            map_engine::init();
            current_data = backup_data;
            return map_engine::run_map(map_engine::load_from_save{&current_data});
         }
         return map_engine::result_return_to_title{};
      }();
      while (true) {
         // Could maybe do this with a visitor?
         if (std::holds_alternative<map_engine::result_game_over>(map_result)) {
            do_game_over();
            break;
         }
         else if (std::holds_alternative<map_engine::result_return_to_title>(map_result)) {
            break;
         }
         else if (const auto* map_res = std::get_if<map_engine::load_map>(&map_result)) {
            map_result = map_engine::run_map(*map_res);
         }
      }
   }
}
