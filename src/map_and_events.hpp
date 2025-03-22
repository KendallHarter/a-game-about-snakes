#ifndef MAP_AND_EVENTS_HPP
#define MAP_AND_EVENTS_HPP

#include "gba.hpp"

#include "animation.hpp"
#include "constants.hpp"
#include "static_vector.hpp"

#include "generated/events.hpp"

#include <variant>

struct save_data;

namespace map_engine {

enum struct move_walkers {
   yes,
   no
};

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
   int event_index;
   const walker_event* base;
   obj_animation_handler handler;

   walker(int x, int y, int event_index, const walker_event* base, obj_animation_handler handler) noexcept
      : x{x}
      , y{y}
      , x_change{0}
      , y_change{0}
      , prev_x_change{0}
      , prev_y_change{0}
      , event_index{event_index}
      , base{base}
      , handler{handler}
   {}

   void step(
      const gba::obj obj,
      const camera cam,
      const map_data& map,
      const static_vector<walker*, max_num_walkers>& walkers,
      move_walkers should_move) noexcept;
};

void init() noexcept;

struct load_map {
   int player_x;
   int player_y;
   events::map_names map_index;
   int event_layer_no;
   const obj_animation_frame* player_anim;
};

struct load_from_save {
   const save_data* load_from;
};

using map_load_option = std::variant<load_map, load_from_save>;

struct result_return_to_title {};

struct result_game_over {};

using run_map_result = std::variant<load_map, result_return_to_title, result_game_over>;

run_map_result run_map(const map_load_option& opt) noexcept;

} // namespace map_engine

#endif // MAP_AND_EVENTS_HPP
