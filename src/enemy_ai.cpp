#include "enemy_ai.hpp"

#include "generated/enemy_ai_get_args.hpp"

#include "globals.hpp"

namespace {

int get_random_target(std::span<const combatant> select_from, const skill& skill_to_use) noexcept
{
   auto random_targets
      = select_from | std::views::enumerate | std::views::filter([&](const auto& index_combatant) noexcept {
           const auto& [i, c] = index_combatant;
           (void)i;
           return can_target(c, skill_to_use.dead_targetting_type());
        });
   if (random_targets.empty()) {
      return -1;
   }
   const auto random_target_index
      = std::uniform_int_distribution<int>{0, std::ranges::distance(random_targets) - 1}(global_prng);
   return std::get<0>(*std::ranges::next(random_targets.begin(), random_target_index));
}

} // end anonymous namespace

bool can_target(const combatant& c, dead_targetting dead_target_option) noexcept
{
   if (c.stats.max_hp == 0) {
      return false;
   }
   else if (dead_target_option == dead_targetting::can_only_target && c.cur_hp == 0) {
      return true;
   }
   else if (dead_target_option == dead_targetting::cannot_target && c.cur_hp > 0) {
      return true;
   }
   else if (dead_target_option == dead_targetting::can_target) {
      return true;
   }
   return false;
}

enemy_ai_result do_enemy_ai(
   std::span<const char8_t> ai,
   int ai_index,
   std::array<combatant, 8>& enemies,
   int enemy_index,
   enemy_ai_parameters& params) noexcept
{
   const auto get_target = [&]() -> const combatant& {
      return params.target_index < std::ssize(enemies)
              ? enemies[params.target_index]
              : current_data.player_stats[params.target_index - std::ssize(enemies)];
   };

   for (int i = ai_index; i < std::ssize(ai); ++i) {
      switch (ai[i]) {
      case ai_commands::reset_ai: {
         return {0, turn_reset{}};
      } break;

      case ai_commands::jump: {
         const auto [offset] = get_ai_args<ai_commands::jump>(i, ai);
         i += offset;
      } break;

      case ai_commands::set_target_to_self: {
         params.target_index = enemy_index;
      } break;

      case ai_commands::set_target_to_random_enemy: {
         const auto [skill_index] = get_ai_args<ai_commands::set_target_to_random_enemy>(i, ai);
         params.target_index = get_random_target(enemies, skills[std::to_underlying(skill_index)]);
         if (params.target_index == -1) {
            params.target_index = enemy_index;
         }
      } break;

      case ai_commands::set_target_to_random_player: {
         const auto [skill_index] = get_ai_args<ai_commands::set_target_to_random_enemy>(i, ai);
         const auto offset = get_random_target(current_data.player_stats, skills[std::to_underlying(skill_index)]);
         if (offset == -1) {
            params.target_index = enemy_index;
         }
         else {
            params.target_index = std::ssize(enemies) + offset;
         }
      } break;

      case ai_commands::use_skill: {
         const auto [skill_index] = get_ai_args<ai_commands::use_skill>(i, ai);

         const auto& skill_to_use = skills[std::to_underlying(skill_index)];

         switch (skill_to_use.targetting_type) {
         case target_type::single:
            if (params.target_index != -1) {
               return {
                  i + 1,
                  user_skill_and_target{enemies[enemy_index], skill_to_use, single_target_choice{params.target_index}}};
            }
            break;

         case target_type::party:
            if (params.target_index != -1) {
               const auto targetting_enemies = params.target_index < std::ssize(enemies);
               return {
                  i + 1,
                  user_skill_and_target{enemies[enemy_index], skill_to_use, party_target_choice{targetting_enemies}}};
            }
            break;

         case target_type::all: {
            const auto filt = [&](const combatant& c) { return can_target(c, skill_to_use.dead_targetting_type()); };
            auto valid_enemies = enemies | std::views::filter(filt);
            auto valid_players = current_data.player_stats | std::views::filter(filt);
            if (!valid_enemies.empty() || !valid_players.empty()) {
               return {i + 1, user_skill_and_target{enemies[enemy_index], skill_to_use, all_target_choice{}}};
            }
         } break;

         case target_type::self:
            return {i + 1, user_skill_and_target{enemies[enemy_index], skill_to_use, self_target_choice{enemy_index}}};
            break;
         }
      } break;

      case ai_commands::show_text: {
         const auto [text_length] = get_ai_args<ai_commands::show_text>(i, ai);
         const auto text_to_show = ai.subspan(i + 1, text_length);
         i += text_length;
         return {i + 1, display_text{text_to_show}};
      } break;

      case ai_commands::if_rand_percent_else: {
         const auto [percent, false_offset] = get_ai_args<ai_commands::if_rand_percent_else>(i, ai);
         auto dist = std::uniform_int_distribution<std::int8_t>{0, 99};
         // if this condition is true, the false branch is taken
         if (dist(global_prng) >= percent) {
            i += false_offset;
         }
      } break;

      case ai_commands::if_stat_less_else: {
         const auto [stat_to_use, value, false_offset] = get_ai_args<ai_commands::if_stat_less_else>(i, ai);
         const auto stat_value = get_target().get_stat(stat_to_use);
         if (stat_value >= value) {
            i += false_offset;
         }
      } break;

      case ai_commands::if_hp_percent_less_else: {
         const auto [percent, false_offset] = get_ai_args<ai_commands::if_hp_percent_less_else>(i, ai);
         const auto& target = get_target();
         const auto hp_percent = 100 * target.cur_hp / target.stats.max_hp;
         if (hp_percent >= percent) {
            i += false_offset;
         }
      } break;
      }
   }
   return {0, turn_reset{}};
}
