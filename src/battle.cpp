#include "battle.hpp"

#include "generated/bg_pal0.hpp"
#include "generated/enemy_graphics/test_enemy.hpp"
#include "generated/enemy_graphics/test_enemy_pal.hpp"
#include "generated/font.hpp"
#include "generated/obj_pal0.hpp"
#include "generated/snake_walk.hpp"
#include "generated/walk.hpp"

#include "animation.hpp"
#include "common.hpp"
#include "gba.hpp"

#include <iterator>
#include <ranges>

battle_result do_battle(events::battle_names battle) noexcept
{
   gba::keypad_status keypad;

   disable_all_sprites();

   {
      using namespace gba::bg_opt;
      gba::dma3_copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::bg_palette_addr32(0));
      gba::dma3_copy(std::begin(bg_pal0::font), std::end(bg_pal0::font), gba::bg_char_tile_loc32(0));
      gba::bg0.set_options(
         gba::bg_options{}.set(screen_size::text_256x256).set(gba::bg_opt::screen_base_block::b58).set(priority::p0));
      gba::bg0.set_scroll(0, 0);
      draw_text_box(gba::bg_opt::screen_base_block::b58, 0, 0, 30, 3);
      draw_text_box(gba::bg_opt::screen_base_block::b58, 0, 14, 30, 6);
   }

   constexpr auto base_y = 32;
   constexpr std::pair<std::int16_t, std::int16_t> enemy_locs[]{
      {128, base_y},
      {128, base_y + 44},
      {88, base_y},
      {88, base_y + 44},
      {48, base_y},
      {48, base_y + 44},
      {8, base_y},
      {8, base_y + 44},
   };
   constexpr std::pair<std::int16_t, std::int16_t> player_locs[]{
      {200, base_y}, {200, base_y + 20}, {200, base_y + 40}, {200, base_y + 60}};
   for (const auto&& [i, loc] : std::views::enumerate(enemy_locs)) {
      using namespace gba::obj_opt;
      const auto test = gba::obj{i};
      test.set_attr0(gba::obj_attr0_options{}.set(shape::square).set(display::enable));
      test.set_attr1(gba::obj_attr1_options{}.set(size::s32x32));
      test.set_loc(loc.first, loc.second);
      test.set_tile_and_attr2(0, gba::obj_attr2_options{}.set(palette_num::p1));
   }
   gba::dma3_copy(std::begin(test_enemy::sprite), std::end(test_enemy::sprite), gba::obj_tile_addr32(0));
   gba::dma3_copy(std::begin(test_enemy::palette), std::end(test_enemy::palette), gba::obj_palette_addr32(1));

   for (const auto&& [i, loc] : std::views::enumerate(player_locs)) {
      using namespace gba::obj_opt;
      const auto test = gba::obj{static_cast<int>(i + std::size(enemy_locs))};
      test.set_attr0(gba::obj_attr0_options{}.set(display::enable).set(shape::vertical));
      test.set_attr1(gba::obj_attr1_options{}.set(size::v8x16));
      test.set_attr2(gba::obj_attr2_options{}.set(palette_num::p0));
      test.set_loc(loc.first, loc.second);
      obj_animation_handler dummy{
         test, static_cast<std::uint16_t>(32 * 32 / 8 / 8 + i * 2), animations::walk_left_idle, obj_pal0::snake_walk};
      (void)dummy;
   }
   gba::dma3_copy(std::begin(obj_pal0::palette), std::end(obj_pal0::palette), gba::obj_palette_addr32(0));

   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(gba::lcd_options{}
                              .set(display_bg0::on)
                              .set(display_obj::on)
                              .set(bg_mode::mode_0)
                              .set(obj_char_mapping::one_dimensional));
   }

   while (!keypad.b_pressed()) {
      keypad.update();
   }
   return battle_result::win;
}
