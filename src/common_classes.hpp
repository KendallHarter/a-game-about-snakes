#ifndef COMMON_CLASSES_HPP
#define COMMON_CLASSES_HPP

#include <cstdint>

// Represents a single frame of an animation
struct obj_animation_frame {
   // Duration in frames
   std::uint8_t duration;
   // Holds vflip, hflip, should palette change, and palette number
   std::uint8_t various_data;
   // The size of the sprite (number of 32-bit words)
   // This is only included per frame because we have 8 bits to spare
   std::uint8_t sprite_size;
   // The index of the next frame of animation
   std::uint8_t next_frame;
   // Offset for the graphics for this frame
   std::uint16_t graphic_offset;

   std::uint8_t palette_num() const noexcept { return various_data & 0x0F; }

   bool vflip() const noexcept { return various_data & 0b0001'0000; }

   bool hflip() const noexcept { return various_data & 0b0010'0000; }

   bool change_palette() const noexcept { return various_data & 0b0100'0000; }
};

#endif // COMMON_CLASSES_HPP
