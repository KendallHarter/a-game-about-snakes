#ifndef BATTLE_HPP
#define BATTLE_HPP

#include "generated/events.hpp"

enum struct battle_result {
   win,
   lose
};

battle_result do_battle(events::battle_names battle) noexcept;

#endif // BATTLE_HPP
