#include "battle.hpp"

#include "generated/battles.hpp"
#include "generated/bg_pal0.hpp"
#include "generated/font.hpp"
#include "generated/obj_pal0.hpp"
#include "generated/obj_pal1.hpp"
#include "generated/obj_pal2.hpp"
#include "generated/obj_pal3.hpp"
#include "generated/snake_walk.hpp"
#include "generated/walk.hpp"

#include "animation.hpp"
#include "common.hpp"
#include "constants.hpp"
#include "gba.hpp"
#include "globals.hpp"

#include <iterator>
#include <ranges>
#include <variant>

namespace {

struct soft_reset {};
struct b_pressed {};
struct single_target_choice {
   bool enemies_targeted;
   int x;
   int y;
};

int calc_enemy_offset(int x, int y) noexcept { return 6 - x * 2 + y; }

using single_target_result = std::variant<soft_reset, b_pressed, single_target_choice>;

single_target_result select_single_target(
   gba::keypad_status& keypad,
   const std::array<combatant, 8>& enemies,
   default_target target,
   bool can_target_dead,
   int default_x,
   int default_y) noexcept
{
   const auto start_enemy_arrow_obj = 0;
   const auto start_player_arrow_obj = 8;
   int x = default_x;
   int y = default_y;
   bool targetting_enemies = target == default_target::enemies;

   const auto can_target
      = [&](const combatant& c) noexcept { return c.stats.max_hp != 0 && (can_target_dead || c.cur_hp > 0); };
   const auto find_first_valid_enemy = [&]() noexcept -> std::pair<int, int> {
      for (int x = 3; x >= 0; --x) {
         for (int y = 0; y < 2; ++y) {
            if (can_target(enemies[calc_enemy_offset(x, y)])) {
               return {x, y};
            }
         }
      }
      return {3, 0};
   };
   const auto find_first_valid_player = [&]() noexcept -> std::pair<int, int> {
      for (int y = 0; y < 3; ++y) {
         if (can_target(current_data.player_stats[y])) {
            return {0, y};
         }
      }
      return {0, 0};
   };

   std::tie(x, y) = targetting_enemies ? find_first_valid_enemy() : find_first_valid_player();

   while (true) {
      wait_one_frame();

      keypad.update();

      // disable old arrow
      const auto old_arrow_obj_no
         = targetting_enemies ? start_enemy_arrow_obj + calc_enemy_offset(x, y) : start_player_arrow_obj + y;
      const gba::obj old_arrow_obj{old_arrow_obj_no};
      old_arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::disable));

      if (keypad.soft_reset_buttons_held()) {
         return soft_reset{};
      }
      else if (keypad.b_pressed()) {
         return b_pressed{};
      }
      else if (keypad.a_pressed()) {
         return single_target_choice{targetting_enemies, x, y};
      }

      int x_change = 0;
      int y_change = 0;
      // only allow one of left/right and up/down to simplify things
      if (keypad.left_pressed()) {
         x_change = -1;
      }
      else if (keypad.right_pressed()) {
         x_change = 1;
      }
      else if (keypad.up_pressed()) {
         y_change = -1;
      }
      else if (keypad.down_pressed()) {
         y_change = 1;
      }

      if (targetting_enemies) {
         const int target_y = std::clamp(y + y_change, 0, 1);
         // If up or down was pressed we always want to move rows if applicable
         if (target_y != y) {
            // We want 1, 3, 5, 7 if on the second row; otherwise 0, 2, 4, 6
            auto enemy_row = enemies | std::views::drop(static_cast<int>(target_y == 1)) | std::views::stride(2)
                           | std::views::filter(can_target);
            if (!enemy_row.empty()) {
               // start scanning
               static constexpr int x_offsets[]{0, -1, 1, -2, 2, -3, 3};
               for (const auto& x_off : x_offsets) {
                  const auto test_x = std::clamp(x + x_off, 0, 3);
                  if (can_target(enemies[calc_enemy_offset(test_x, target_y)])) {
                     x = test_x;
                     break;
                  }
               }
               y = target_y;
            }
         }
         else if (x_change != 0) {
            bool changed = false;
            for (int test_x = x + x_change; test_x >= 0 && test_x < 4; test_x += x_change) {
               for (const auto& test_y : {y, y == 0 ? 1 : 0}) {
                  if (can_target(enemies[calc_enemy_offset(test_x, test_y)])) {
                     x = test_x;
                     y = test_y;
                     changed = true;
                     break;
                  }
               }
               if (changed) {
                  break;
               }
            }
            // Switch to targetting allies instead of enemies when right is pushed and there was no change
            if (!changed && x_change == 1) {
               targetting_enemies = false;
               y = 0;
               x = 0;
            }
         }
      }
      else {
         for (int test_y = y + y_change; test_y >= 0 && test_y <= 3; test_y += y_change) {
            if (can_target(current_data.player_stats[test_y])) {
               y = test_y;
               break;
            }
         }
         if (x_change == -1) {
            targetting_enemies = true;
            std::tie(x, y) = find_first_valid_enemy();
         }
      }

      const auto arrow_obj_no
         = targetting_enemies ? start_enemy_arrow_obj + calc_enemy_offset(x, y) : start_player_arrow_obj + y;
      const gba::obj arrow_obj{arrow_obj_no};
      arrow_obj.set_attr0(gba::obj_attr0_options{}.set(gba::obj_opt::display::enable));
   }
}

} // end anonymous namespace

battle_result do_battle(events::battle_names battle) noexcept
{
   gba::keypad_status keypad;
   keypad.update();
   keypad.update();
   disable_all_sprites();

   const auto battle_enemies = battles[static_cast<unsigned int>(battle)];
   std::array<combatant, 8> enemies;
   std::ranges::transform(battle_enemies.enemy_indexes, enemies.begin(), [](const auto& i) noexcept {
      if (i != static_cast<std::uint16_t>(enemy_indexes::no_enemy)) {
         const auto& s = enemy_information[i].stats;
         return combatant{.cur_hp = s.max_hp, .cur_mp = s.max_mp, .stats = s};
      }
      else {
         return combatant{.cur_hp = 0, .cur_mp = 0, .stats = {}};
      }
   });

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

   static constexpr auto base_y = 32;
   static constexpr std::pair<std::int16_t, std::int16_t> enemy_locs[]{
      {128, base_y},
      {128, base_y + 44},
      {88, base_y},
      {88, base_y + 44},
      {48, base_y},
      {48, base_y + 44},
      {8, base_y},
      {8, base_y + 44},
   };
   static constexpr std::pair<std::int16_t, std::int16_t> player_locs[]{
      {200, base_y}, {200, base_y + 20}, {200, base_y + 40}, {200, base_y + 60}};

   // Due to weirdness with sprites on the same priority layers we put these sprites at the end of
   // the list so the damage numbers can appear on top of them with the same priority
   // Copy in enemy sprites and palettes
   for (const auto&& [i, loc, enemy_index] :
        std::views::zip(std::views::iota(0), enemy_locs, battle_enemies.enemy_indexes)) {
      using namespace gba::obj_opt;
      if (enemies[i].cur_hp != 0) {
         const auto& enemy_pal = enemy_information[enemy_index].palette;
         const auto& enemy_sprite = enemy_information[enemy_index].sprite;
         const auto enemy_obj = gba::obj{127 - i};
         enemy_obj.set_attr0(gba::obj_attr0_options{}.set(shape::square).set(display::enable));
         enemy_obj.set_attr1(gba::obj_attr1_options{}.set(size::s32x32).set(vflip::disable).set(hflip::disable));
         enemy_obj.set_loc(loc.first, loc.second);
         enemy_obj.set_tile_and_attr2(16 * i, gba::obj_attr2_options{}.set(palette_num{i}).set(priority::p0));
         gba::dma3_copy(std::begin(enemy_pal), std::end(enemy_pal), gba::obj_palette_addr32(i));
         gba::dma3_copy(std::begin(enemy_sprite), std::end(enemy_sprite), gba::obj_tile_addr32(16 * i));
      }
   }

   // Copy in player sprites and palettes
   for (const auto&& [i, loc] : std::views::enumerate(player_locs)) {
      using namespace gba::obj_opt;
      const auto player_obj = gba::obj{static_cast<int>(127 - i - std::ssize(enemy_locs))};
      player_obj.set_attr0(gba::obj_attr0_options{}.set(display::enable).set(shape::vertical));
      player_obj.set_attr1(gba::obj_attr1_options{}.set(size::v8x16).set(vflip::disable).set(hflip::disable));
      player_obj.set_attr2(gba::obj_attr2_options{}.set(palette_num{8 + i}).set(priority::p0));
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

   const auto start_free_sprite_tile = 16 * 8 + std::ssize(player_locs) * 2;
   const auto start_free_obj = 0;

   // copy arrow and damage numbers into sprite tiles
   const auto arrow_tile_loc = gba::obj_tile_addr32(start_free_sprite_tile);
   const auto arrow_graphics = std::begin(bg_pal0::font) + arrow_no_background * tile_uint32_size;
   const auto transparent_zero_graphics = std::begin(bg_pal0::font) + damage_numbers_start * tile_uint32_size;
   std::copy(arrow_graphics, arrow_graphics + tile_uint32_size, arrow_tile_loc);
   std::copy(
      transparent_zero_graphics,
      transparent_zero_graphics + tile_uint32_size * battle_graphics_length,
      arrow_tile_loc + tile_uint32_size);
   std::copy(std::begin(bg_pal0::palette), std::end(bg_pal0::palette), gba::obj_palette_addr32(12));

   // Setup arrows to be shown (which can be disabled/enabled)
   // enemies
   const auto start_enemy_arrow_obj = start_free_obj;
   const auto start_player_arrow_obj = start_free_obj + std::ssize(enemy_locs);
   const auto set_arrow_at_loc = [](int arrow_obj_no, int x, int y) noexcept {
      using namespace gba::obj_opt;
      const gba::obj arrow_obj{arrow_obj_no};
      arrow_obj.set_loc(x, y);
      arrow_obj.set_tile(start_free_sprite_tile);
      arrow_obj.set_attr0(gba::obj_attr0_options{}.set(shape::square).set(display::disable));
      arrow_obj.set_attr1(gba::obj_attr1_options{}.set(size::s8x8).set(vflip::disable).set(hflip::disable));
      arrow_obj.set_attr2(gba::obj_attr2_options{}.set(palette_num::p12).set(priority::p0));
   };

   for (const auto&& [i, offset] : std::views::enumerate(enemy_locs)) {
      set_arrow_at_loc(start_enemy_arrow_obj + i, offset.first - 8, offset.second + 16 - 4);
   }

   // players
   for (const auto&& [i, offset] : std::views::enumerate(player_locs)) {
      set_arrow_at_loc(start_player_arrow_obj + i, offset.first - 8, offset.second + 8 - 4);
   }

   // some damage numbers for testing
   // enemies
   // const auto first_damage_obj = start_free_obj + std::ssize(enemy_locs) + std::ssize(player_locs);
   // for (const auto&& [enemy_no, offset] : std::views::enumerate(enemy_locs)) {
   //    for (int i = 0; i < 5; ++i) {
   //       using namespace gba::obj_opt;
   //       const gba::obj damage_obj{first_damage_obj + i + enemy_no * 5};
   //       damage_obj.set_loc(offset.first + 6 * i, offset.second + 32 - 8);
   //       damage_obj.set_tile(start_free_sprite_tile + 10);
   //       damage_obj.set_attr0(gba::obj_attr0_options{}.set(shape::square).set(display::enable));
   //       damage_obj.set_attr1(gba::obj_attr1_options{}.set(size::s8x8).set(vflip::disable).set(hflip::disable));
   //       damage_obj.set_attr2(gba::obj_attr2_options{}.set(palette_num::p12).set(priority::p0));
   //    }
   // }

   // // players
   // const auto first_player_damage_obj = first_damage_obj + std::ssize(enemy_locs) * 5;
   // for (const auto&& [player_no, offset] : std::views::enumerate(player_locs)) {
   //    const auto [num_tiles, tile_start] = player_no != 3 ? std::make_pair(5, start_free_sprite_tile + 1) :
   //    std::make_pair(3, start_free_sprite_tile + 21); for (int i = 0; i < num_tiles; ++i) {
   //       using namespace gba::obj_opt;
   //       const gba::obj damage_obj{first_player_damage_obj + i + player_no * 5};
   //       if (player_no == 3) {
   //          damage_obj.set_loc(offset.first + 8 * i - 8, offset.second + 16 - 8);
   //       }
   //       else {
   //          damage_obj.set_loc(offset.first + 6 * i - 12, offset.second + 16 - 8);
   //       }
   //       damage_obj.set_tile(tile_start + i);
   //       damage_obj.set_attr0(gba::obj_attr0_options{}.set(shape::square).set(display::enable));
   //       damage_obj.set_attr1(gba::obj_attr1_options{}.set(size::s8x8).set(vflip::disable).set(hflip::disable));
   //       damage_obj.set_attr2(gba::obj_attr2_options{}.set(palette_num::p12).set(priority::p0));
   //    }
   // }

   {
      using namespace gba::lcd_opt;
      gba::lcd.set_options(gba::lcd_options{}
                              .set(display_bg0::on)
                              .set(display_obj::on)
                              .set(bg_mode::mode_0)
                              .set(forced_blank::off)
                              .set(obj_char_mapping::one_dimensional));
   }

   while (true) {
      const auto select_result = select_single_target(keypad, enemies, default_target::enemies, true, 3, 0);
      if (std::holds_alternative<soft_reset>(select_result)) {
         return battle_result::soft_reset;
      }
      else if (std::holds_alternative<single_target_choice>(select_result)) {
         const auto [targetting_enemies, x, y] = *std::get_if<single_target_choice>(&select_result);
         if (targetting_enemies) {
            const auto enemy_no = calc_enemy_offset(x, y);
            const auto base_loc = enemy_locs[enemy_no];
            const gba::obj enemy_obj{127 - enemy_no};
            if (enemies[enemy_no].cur_hp == 0) {
               enemies[enemy_no].cur_hp = 1;
               enemy_obj.set_attr0(
                  gba::obj_attr0_options{}.set(gba::obj_opt::display::enable).set(gba::obj_opt::rot_scale::disable));
               enemy_obj.set_loc(base_loc.first, base_loc.second);
            }
            else {
               enemies[enemy_no].cur_hp = 0;
               gba::rot_scale_params test{};
               test.a = gba::float_to_fixed(1.0);
               test.b = 0;
               test.c = 0;
               test.d = gba::float_to_fixed(1.0);
               gba::set_obj_rot_scale(1, test);
               using namespace gba::obj_opt;
               enemy_obj.set_attr0(gba::obj_attr0_options{}.set(double_size::disable).set(rot_scale::enable));
               enemy_obj.set_attr1(gba::obj_attr1_options{}.set(rot_scale_param::p1));
               // Enabling rot/scale means we need to move the sprite to have it remain in the same place
               enemy_obj.set_loc(base_loc.first - 16, base_loc.second - 16);
               for (int i = 0; i < 16; ++i) {
                  test.b = 0b0000'0001'0000'0000 * i;
                  // test.c = test.b;
                  keypad.update();
                  if (keypad.soft_reset_buttons_held()) {
                     return battle_result::soft_reset;
                  }
                  gba::set_obj_rot_scale(1, test);
                  wait_one_frame();
               }

               enemy_obj.set_attr0(
                  gba::obj_attr0_options{}.set(gba::obj_opt::display::disable).set(gba::obj_opt::rot_scale::disable));
            }
         }
      }
      else if (std::holds_alternative<b_pressed>(select_result)) {
         break;
      }
   }

   return battle_result::win;
}
