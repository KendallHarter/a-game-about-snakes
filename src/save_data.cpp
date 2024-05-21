#include "save_data.hpp"

#include "gba.hpp"

namespace {

volatile std::uint8_t* file_addr(int file_no) noexcept
{
   GBA_ASSERT(file_no > 0 && file_no < num_files);
   return gba::sram_addr() + sizeof(global_save_data) + file_no * sizeof(save_data);
}

} // end anonymous namespace

void save_data::save_map_data(
   std::uint8_t event_layer_num,
   const map_engine::walker& player,
   const static_vector<map_engine::walker*, max_num_walkers>& walkers) noexcept
{
   static constexpr auto anim_to_dir = [](const obj_animation_frame* anim) {
      if (anim == animations::walk_up || anim == animations::walk_up_idle) {
         return direction::up;
      }
      else if (anim == animations::walk_down || anim == animations::walk_down_idle) {
         return direction::down;
      }
      else if (anim == animations::walk_left || anim == animations::walk_left_idle) {
         return direction::left;
      }
      else if (anim == animations::walk_right || anim == animations::walk_right_idle) {
         return direction::right;
      }
      std::unreachable();
   };
   event_layer_no = event_layer_num;
   player_x = player.x;
   player_y = player.y;
   player_dir = anim_to_dir(player.handler.current_animation());
   num_walkers = static_cast<decltype(num_walkers)>(walkers.size() - 1);
   int copy_dest = 0;
   for (const auto& copy_from : walkers) {
      if (copy_from == &player) {
         continue;
      }
      auto& copy_to = walker_data[copy_dest];
      copy_dest += 1;
      copy_to.x = copy_from->x;
      copy_to.y = copy_from->y;
      copy_to.cur_direction = anim_to_dir(copy_from->handler.current_animation());
      copy_to.event_index = copy_from->event_index;
   }
}

void save_data::set_to_zero() noexcept
{
   // clang-format off
   // This is _normally_ bad, but we know this is standard layout so just setting it to zero should be fine
   #pragma GCC diagnostic push
   #pragma GCC diagnostic ignored "-Wclass-memaccess"
   std::memset(this, 0, sizeof(*this));
   #pragma GCC diagnostic pop
   // clang-format on
}

save_data_header load_file_header(int file_no) noexcept { return sram_read<save_data_header>(file_addr(file_no)); }

global_save_data load_global_data() noexcept { return sram_read<global_save_data>(gba::sram_addr()); }

void save_to_file(const save_data& to_save, int file_no) noexcept
{
   sram_write(to_save, file_addr(file_no));
   // TODO: Have this elsewhere?
   global_save_data global_data;
   global_data.last_save_data = file_no;
   sram_write(global_data, gba::sram_addr());
}

save_data load_save_file(int file_no) noexcept { return sram_read<save_data>(file_addr(file_no)); }
