#ifndef MAP_AND_EVENTS_HPP
#define MAP_AND_EVENTS_HPP

#include "gba.hpp"

#include "animation.hpp"
#include "constants.hpp"
#include "static_vector.hpp"

namespace map_engine {

// The maximum number of walker events on one map (this number includes the player character)
inline constexpr auto max_num_walkers = 32;

struct camera {
   int x;
   int y;
};

struct sized_obj {
   int x;
   int y;
   int width;
   int height;
};

struct walker {
   int x;
   int y;
   int x_change;
   int y_change;
   int prev_x_change;
   int prev_y_change;
   const walker_event* base;
   obj_animation_handler handler;

   walker(int x, int y, const walker_event* base, obj_animation_handler handler) noexcept
      : x{x}, y{y}, x_change{0}, y_change{0}, prev_x_change{0}, prev_y_change{0}, base{base}, handler{handler}
   {}

   void step(
      const gba::obj obj,
      const camera cam,
      const map_data& map,
      const static_vector<walker*, max_num_walkers>& walkers) noexcept;
};

void init() noexcept;

void run_map(
   int player_x,
   int player_y,
   const map_data& map,
   int event_layer_no,
   obj_animation_frame* player_anim = nullptr) noexcept;

} // namespace map_engine

#endif // MAP_AND_EVENTS_HPP
