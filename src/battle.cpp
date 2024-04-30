#include "battle.hpp"

#include "generated/battles.hpp"
#include "generated/bg_pal0.hpp"
#include "generated/enemy_graphics/test_enemy.hpp"
#include "generated/enemy_graphics/test_enemy_pal.hpp"
#include "generated/font.hpp"
#include "generated/obj_pal0.hpp"
#include "generated/obj_pal1.hpp"
#include "generated/obj_pal2.hpp"
#include "generated/obj_pal3.hpp"
#include "generated/snake_walk.hpp"
#include "generated/walk.hpp"

#include "animation.hpp"
#include "common.hpp"
#include "gba.hpp"

#include <iterator>
#include <ranges>

battle_result do_battle(events::battle_names battle) noexcept
{
   disable_all_sprites();

   const auto battle_enemies = battles[static_cast<unsigned int>(battle)];

   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(gba::lcd_options{}
                              .set(display_bg0::on)
                              .set(display_obj::on)
                              .set(bg_mode::mode_0)
                              .set(forced_blank::on)
                              .set(obj_char_mapping::one_dimensional));
   }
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

   // Copy in enemy sprites and palettes
   for (const auto&& [i, loc, enemy_index] :
        std::views::zip(std::views::iota(0), enemy_locs, battle_enemies.enemy_indexes)) {
      const auto& enemy_pal = enemy_information[enemy_index].palette;
      const auto& enemy_sprite = enemy_information[enemy_index].sprite;
      using namespace gba::obj_opt;
      if (enemy_index != static_cast<std::uint16_t>(enemy_indexes::no_enemy)) {
         const auto enemy_obj = gba::obj{i};
         enemy_obj.set_attr0(gba::obj_attr0_options{}.set(shape::square).set(display::enable));
         enemy_obj.set_attr1(gba::obj_attr1_options{}.set(size::s32x32));
         enemy_obj.set_loc(loc.first, loc.second);
         enemy_obj.set_tile_and_attr2(16 * i, gba::obj_attr2_options{}.set(palette_num{i}));
         gba::dma3_copy(std::begin(enemy_pal), std::end(enemy_pal), gba::obj_palette_addr32(i));
         gba::dma3_copy(std::begin(enemy_sprite), std::end(enemy_sprite), gba::obj_tile_addr32(16 * i));
      }
   }

   // Copy in player sprites and palettes
   for (const auto&& [i, loc] : std::views::enumerate(player_locs)) {
      using namespace gba::obj_opt;
      const auto player_obj = gba::obj{static_cast<int>(i + std::size(enemy_locs))};
      player_obj.set_attr0(gba::obj_attr0_options{}.set(display::enable).set(shape::vertical));
      player_obj.set_attr1(gba::obj_attr1_options{}.set(size::v8x16));
      player_obj.set_attr2(gba::obj_attr2_options{}.set(palette_num{8 + i}));
      player_obj.set_loc(loc.first, loc.second);
      // We do this to set-up the player graphics
      obj_animation_handler dummy{
         player_obj, static_cast<std::uint16_t>(16 * 8 + i * 2), animations::walk_left_idle, obj_pal0::snake_walk};
      (void)dummy;
   }
   // TODO: Dynamic player palettes?
   gba::dma3_copy(std::begin(obj_pal0::palette), std::end(obj_pal0::palette), gba::obj_palette_addr32(8));
   gba::dma3_copy(std::begin(obj_pal1::palette), std::end(obj_pal1::palette), gba::obj_palette_addr32(9));
   gba::dma3_copy(std::begin(obj_pal2::palette), std::end(obj_pal2::palette), gba::obj_palette_addr32(10));
   gba::dma3_copy(std::begin(obj_pal3::palette), std::end(obj_pal3::palette), gba::obj_palette_addr32(11));

   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(gba::lcd_options{}
                              .set(display_bg0::on)
                              .set(display_obj::on)
                              .set(bg_mode::mode_0)
                              .set(forced_blank::off)
                              .set(obj_char_mapping::one_dimensional));
   }

   gba::keypad_status keypad;
   keypad.update();
   keypad.update();
   while (!keypad.a_pressed()) {
      keypad.update();
      if (keypad.soft_reset_buttons_held()) {
         return battle_result::soft_reset;
      }
      if (keypad.b_pressed()) {
         return battle_result::lose;
      }
   }
   return battle_result::win;
}
