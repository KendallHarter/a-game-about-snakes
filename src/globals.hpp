#ifndef GLOBALS_HPP
#define GLOBALS_HPP

#include "save_data.hpp"

#include <random>

[[gnu::section(".ewram")]] inline save_data backup_data;
[[gnu::section(".ewram")]] inline save_data current_data;

inline std::minstd_rand global_prng;

#endif // GLOBALS_HPP
