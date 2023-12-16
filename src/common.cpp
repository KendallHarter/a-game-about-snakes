#include "common.hpp"

#include "gba.hpp"

void disable_all_sprites() noexcept
{
   for (int i = 0; i < 128; ++i) {
      using namespace gba::obj_opt;
      gba::obj{i}.set_attr0(gba::obj_attr0_options{}.set(display::disable).set(rot_scale::disable));
   }
}

void wait_one_frame() noexcept
{
   while (gba::in_vblank()) {}
   while (!gba::in_vblank()) {}
}
