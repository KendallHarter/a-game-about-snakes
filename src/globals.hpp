#ifndef GLOBALS_HPP
#define GLOBALS_HPP

#include "save_data.hpp"

[[gnu::section(".ewram")]] inline save_data backup_data;
[[gnu::section(".ewram")]] inline save_data current_data;

#endif // GLOBALS_HPP
