#ifndef ANIMATION_HPP
#define ANIMATION_HPP

#include "common_classes.hpp"
#include "gba.hpp"

struct obj_animation_handler {
public:
   obj_animation_handler(
      gba::obj obj,
      std::uint16_t tile_num,
      const obj_animation_frame* animation_data,
      const std::uint32_t* graphics_data) noexcept
      : current_frame_{0}, tile_num_{tile_num}, animation_data_{animation_data}, graphics_data_{graphics_data}
   {
      frame_counter_ = animation_data_[0].duration;
      copy_graphics();
      apply_obj_properties(obj);
   }

   void step_animation(gba::obj obj) noexcept
   {
      frame_counter_ -= 1;
      if (frame_counter_ == 0) {
         const auto& cur_anim = animation_data_[current_frame_];
         current_frame_ = cur_anim.next_frame;
         const auto& next_anim = animation_data_[cur_anim.next_frame];
         copy_graphics();
         frame_counter_ = next_anim.duration;
      }
      // Always do this because the object could have changed
      apply_obj_properties(obj);
   }

   // Does nothing if the same animation is applied
   void change_animation(gba::obj obj, const obj_animation_frame* animation_data) noexcept
   {
      if (animation_data_ == animation_data) {
         return;
      }
      animation_data_ = animation_data;
      frame_counter_ = animation_data[current_frame_].duration;
      current_frame_ = 0;
      copy_graphics();
      apply_obj_properties(obj);
   }

   // Re-copies graphics and object properties
   void refresh(gba::obj obj) noexcept
   {
      copy_graphics();
      apply_obj_properties(obj);
   }

   const obj_animation_frame* current_animation() const noexcept { return animation_data_; }

   std::uint8_t current_frame() const noexcept { return current_frame_; }

private:
   void copy_graphics() noexcept
   {
      const auto start_loc = graphics_data_ + animation_data_[current_frame_].graphic_offset;
      gba::dma3_copy(
         start_loc, start_loc + animation_data_[current_frame_].sprite_size, gba::obj_tile_addr32(tile_num_));
   }

   void apply_obj_properties(gba::obj obj) noexcept
   {
      using namespace gba::obj_opt;
      const auto& anim = animation_data_[current_frame_];
      obj.set_attr1(gba::obj_attr1_options{}.set(hflip{anim.hflip()}).set(vflip(anim.vflip())));
      if (anim.change_palette()) {
         obj.set_tile_and_attr2(
            gba::preserve, tile_num_, gba::obj_attr2_options{}.set(palette_num{anim.palette_num()}));
      }
      else {
         obj.set_tile(tile_num_);
      }
   }

   std::uint8_t current_frame_;
   std::uint8_t frame_counter_;
   std::uint16_t tile_num_;
   const obj_animation_frame* animation_data_;
   const std::uint32_t* graphics_data_;
};

#endif // ANIMATION_HPP
