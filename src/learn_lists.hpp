#ifndef LEARN_LISTS_HPP
#define LEARN_LISTS_HPP

#include "generated/skills.hpp"

// Skills and items lists
inline constexpr skill_indexes item_skills[]{
   skill_indexes::potion, skill_indexes::big_potion, skill_indexes::reviver, skill_indexes::rejuvenator};

inline constexpr skill_indexes skill_skills[]{
   skill_indexes::heavy_punch,
   skill_indexes::piercing_cry,
   skill_indexes::meditate,
   skill_indexes::blaster,
   skill_indexes::shield_bash,
   skill_indexes::heavy_group_punch,
   skill_indexes::group_blaster,
   skill_indexes::super_blaster};

inline constexpr skill_indexes magic_skills[]{
   skill_indexes::magic_attack,
   skill_indexes::weak_heal,
   skill_indexes::magic_scream,
   skill_indexes::diamond,
   skill_indexes::weak_group_heal,
   skill_indexes::group_diamond,
   skill_indexes::heal,
   skill_indexes::weak_revive,
   skill_indexes::group_revive};

#endif // LEARN_LISTS_HPP
