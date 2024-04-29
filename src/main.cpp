#include "common.hpp"
#include "gba.hpp"
#include "map_and_events.hpp"

#include "generated/test_map.hpp"
#include "generated/title.hpp"

int main()
{
   gba::set_fast_mode();
   while (true) {
      display_bitmap(bitmap_title);
      gba::keypad_status keypad;
      while (!keypad.a_pressed()) {
         keypad.update();
      }

      map_engine::init();
      map_engine::run_map(120, 72, maps::test_map, 0);
   }
}
