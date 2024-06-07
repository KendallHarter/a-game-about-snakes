#include "gba.hpp"

#include "common.hpp"
#include "constants.hpp"
#include "globals.hpp"
#include "map_and_events.hpp"
#include "music_engine.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/font.hpp"
#include "generated/test_map.hpp"
#include "generated/title.hpp"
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
   if (interrupts & gba::interrupt_flag::lcd_v_blank) {
      current_data.frame_count += 1;
      // Advance PRNG
      global_prng();
      gba::acknowledge_interrupts(gba::interrupt_flag::lcd_v_blank);
   }
   else if (interrupts & gba::interrupt_flag::timer_1_overflow) {
      step_interrupt_music();
      gba::acknowledge_interrupts(gba::interrupt_flag::timer_1_overflow);
   }
}

} // end anonymous namespace

int main()
{
   gba::set_fast_mode();
   gba::set_interrupt_handler(interrupt_handler);
   gba::master_enable_interrupts();
   gba::enable_vblank_interrupts();
   gba::enable_interrupts(gba::interrupt_flag::lcd_v_blank);
   init_music_engine();
   set_current_song(&title_song::song);
   while (true) {
      display_bitmap(bitmap_title);
      // Copy font to objects for displaying options
      gba::dma3_copy(
         std::begin(bg_pal0::font), std::end(bg_pal0::font), gba::base_obj_tile_addr32(gba::lcd_opt::bg_mode::mode_3));
      gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::obj_palette_addr32(0));

      // TODO: Automate the version number with Git tags?
      const auto start_obj = display_sprite_text(240 - 8 * 6, 160 - 8, 0, u8"v0.1.0");
      const auto continue_obj = display_sprite_text(80, 110, start_obj, u8"Begin game");
      const auto quick_load_obj = display_sprite_text(80, 118, continue_obj, u8"Load game");
      // Since displaying "Quick load" is conditional, do this hackish thing instead
      const auto arrow_obj_num = quick_load_obj + 10;
      if (backup_data.exists()) {
         display_sprite_text(80, 126, quick_load_obj, u8"Quick load");
      }
      // \x04 is the arrow
      display_sprite_text(72, 110, arrow_obj_num, u8"\x04");

      gba::obj arrow_obj{arrow_obj_num};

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
      while (!keypad.a_pressed()) {
         keypad.update();
         if (keypad.down_pressed()) {
            selection += 1;
         }
         else if (keypad.up_pressed()) {
            selection -= 1;
         }
         if (selection < 0) {
            selection = max_selection;
         }
         else if (selection > max_selection) {
            selection = 0;
         }
         arrow_obj.set_y(110 + selection * 8);
      }

      init_font();
      if (selection == 0) {
         current_data.set_to_zero();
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
               soft_reset = true;
               break;
            }
            else {
               write_to = *std::get_if<std::array<char8_t, max_name_len>>(&result);
            }
         }
         if (!soft_reset) {
            map_engine::init();
            map_engine::run_map(map_engine::load_map{120, 72, events::map_names::test_map, 0, nullptr});
         }
      }
      else if (selection == 1) {
         const auto selection = select_save_file(file_must_exist::yes);
         if (selection != menu_choice::b_pressed && selection != menu_choice::soft_reset_pressed) {
            current_data = load_save_file(selection);
            map_engine::init();
            map_engine::run_map(map_engine::load_from_save{&current_data});
         }
      }
      else if (selection == 2) {
         map_engine::init();
         current_data = backup_data;
         map_engine::run_map(map_engine::load_from_save{&current_data});
      }
   }
}
