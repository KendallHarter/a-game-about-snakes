#ifndef ENEMY_AI_HPP
#define ENEMY_AI_HPP

#include "common_classes.hpp"

#include <span>
#include <tuple>
#include <variant>

struct single_target_choice {
   int index;
};

struct party_target_choice {
   bool targetting_enemies;
};

struct all_target_choice {};

struct self_target_choice {
   int index;
};

using target = std::variant<single_target_choice, party_target_choice, all_target_choice, self_target_choice>;

using user_skill_and_target = std::tuple<combatant&, const skill&, target>;

struct turn_reset {};
struct display_text {
   std::span<const char8_t> text;
};

using enemy_ai_result = std::pair<int, std::variant<turn_reset, display_text, user_skill_and_target>>;

struct enemy_ai_parameters {
   int target_index;
};

bool can_target(const combatant& c, dead_targetting dead_target_option) noexcept;

// TODO: Get rid of this hardcoded 8 somehow?
enemy_ai_result do_enemy_ai(
   std::span<const char8_t> ai,
   int ai_index,
   std::array<combatant, 8>& enemies,
   int enemy_index,
   enemy_ai_parameters& params) noexcept;

#endif // ENEMY_AI_HPP
