#include "common.hpp"
#include "gba.hpp"
#include "map_and_events.hpp"

#include "generated/test_map.hpp"

int main()
{
   gba::set_fast_mode();
   map_engine::init();
   map_engine::run_map(120, 72, maps::test_map, 0);
}
