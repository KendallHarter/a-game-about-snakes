#ifndef GBA_HPP
#define GBA_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <utility>

#ifdef NDEBUG
   #define GBA_ASSERT(cond) (void)(cond)
#else
   // TODO: Improve this; currently just hangs if condition is true
   #define GBA_ASSERT(cond) \
      do {                  \
         while (!(cond)) {} \
      } while (0)
#endif

namespace gba {

inline constexpr bool is_internal_memory(std::uintptr_t loc) noexcept { return loc < 0x0800'0000; }

inline constexpr bool is_external_memory(std::uintptr_t loc) noexcept
{
   return loc >= 0x0800'0000 && loc < 0x1000'0000;
}

inline constexpr std::uintptr_t ewram_start{0x200'0000};
inline constexpr std::uintptr_t ewram_end{ewram_start + 0x40000};

inline constexpr std::uintptr_t iwram_start{0x400'0000};
inline constexpr std::uintptr_t iwram_end{iwram_start + 0x8000};

inline constexpr std::uintptr_t game_pack_start{0x800'0000};
inline constexpr std::uintptr_t game_pack_end{game_pack_start + 0x600'0000};

namespace lcd_opt {

enum class bg_mode {
   mode_0,
   mode_1,
   mode_2,
   mode_3,
   mode_4,
   mode_5
};

enum class frame_select {
   frame_0,
   frame_1
};

enum class oam_access_during_hblank {
   disabled,
   enabled
};

enum class obj_char_mapping {
   two_dimensional,
   one_dimensional
};

enum class forced_blank {
   off,
   on
};

enum class display_bg0 {
   off,
   on
};

enum class display_bg1 {
   off,
   on
};

enum class display_bg2 {
   off,
   on
};

enum class display_bg3 {
   off,
   on
};

enum class display_obj {
   off,
   on
};

enum class display_window_0 {
   off,
   on
};

enum class display_window_1 {
   off,
   on
};

enum class display_window_obj {
   off,
   on
};

} // namespace lcd_opt

namespace dma_opt {

enum class dest_addr_cntrl {
   increment,
   decrement,
   fixed,
   inc_reload
};

enum class source_addr_cntrl {
   increment,
   decrement,
   fixed
};

enum class repeat {
   off,
   on
};

enum class transfer_type {
   bits_16,
   bits_32
};

// This can't be used to access SRAM so we'll never actually use it
// enum class to_game_pak {
//    no = 0,
//    yes = 1
// };

enum class start_timing {
   immediate,
   vblank,
   hblank,
   special
};

enum class irq {
   disable,
   enable
};

enum class enable {
   off,
   on
};

} // namespace dma_opt

namespace bg_opt {

enum class priority {
   p0,
   p1,
   p2,
   p3
};

// This is the offset to BG tile data
enum class char_base_block {
   b0,
   b16,
   b32,
   b48
};

enum class mosaic {
   disable,
   enable
};

enum class colors_palettes {
   c16_p16,
   c256_p1
};

// TODO: Is there a better way of representing this?

// This is the offset to BG map data
enum class screen_base_block {
   b0,
   b2,
   b4,
   b6,
   b8,
   b10,
   b12,
   b14,
   b16,
   b18,
   b20,
   b22,
   b24,
   b26,
   b28,
   b30,
   b32,
   b34,
   b36,
   b38,
   b40,
   b42,
   b44,
   b46,
   b48,
   b50,
   b52,
   b54,
   b56,
   b58,
   b60,
   b62
};

enum class display_area_overflow {
   transparent,
   wraparound
};

enum class screen_size {
   text_256x256,
   text_512x256,
   text_256x512,
   text_512x512,

   rot_scale_128x128 = 0,
   rot_scale_256x256 = 1,
   rot_scale_512x512 = 2,
   rot_scale_1024x1024 = 3
};

} // namespace bg_opt

// TODO: There are some conflicting flags here that edit the same bits
//       Is there a better way to abstract them and have them be consistent?
namespace obj_opt {

enum struct rot_scale {
   disable,
   enable
};

enum struct double_size {
   disable,
   enable
};

enum struct display {
   enable,
   disable
};

enum struct mode {
   normal,
   semi_transparent,
   obj_window
};

enum struct mosaic {
   disable,
   enable
};

enum struct colors_pal {
   c16_p16,
   c256_p1
};

enum struct shape {
   square,
   horizontal,
   vertical
};

enum struct hflip {
   disable,
   enable
};

enum struct vflip {
   disable,
   enable
};

// TODO: Same as above, is there a better way to represent this?

enum struct rot_scale_param {
   p0,
   p1,
   p2,
   p3,
   p4,
   p5,
   p6,
   p7,
   p8,
   p9,
   p10,
   p11,
   p12,
   p13,
   p14,
   p15,
   p16,
   p17,
   p18,
   p19,
   p20,
   p21,
   p22,
   p23,
   p24,
   p25,
   p26,
   p27,
   p28,
   p29,
   p30,
   p31
};

enum struct size {
   s8x8,
   s16x16,
   s32x32,
   s64x64,

   h16x8 = 0,
   h32x8 = 1,
   h32x16 = 2,
   h64x32 = 3,

   v8x16 = 0,
   v8x32 = 1,
   v16x32 = 2,
   v32x64 = 3
};

enum struct priority {
   p0,
   p1,
   p2,
   p3
};

enum struct palette_num {
   p0,
   p1,
   p2,
   p3,
   p4,
   p5,
   p6,
   p7,
   p8,
   p9,
   p10,
   p11,
   p12,
   p13,
   p14,
   p15
};

} // namespace obj_opt

namespace timer_opt {

enum struct prescaler {
   f_1,
   f_64,
   f_256,
   f_1024
};

enum struct count_up {
   disable,
   enable
};

enum struct irq {
   disable,
   enable
};

enum struct timer_enable {
   stop,
   start
};

} // namespace timer_opt

namespace sound_opt {

enum struct gb_sound_volume {
   p25,
   p50,
   p100
};

enum struct dma_sound_a_volume {
   p50,
   p100
};

enum struct dma_sound_b_volume {
   p50,
   p100
};

enum struct dma_sound_a_right {
   disable,
   enable
};

enum struct dma_sound_a_left {
   disable,
   enable
};

enum struct dma_sound_a_timer {
   t0,
   t1
};

enum struct dma_sound_b_right {
   disable,
   enable
};

enum struct dma_sound_b_left {
   disable,
   enable
};

enum struct dma_sound_b_timer {
   t0,
   t1
};

enum struct gb_sound_volume_right {
   v0,
   v1,
   v2,
   v3,
   v4,
   v5,
   v6,
   v7
};

enum struct gb_sound_volume_left {
   v0,
   v1,
   v2,
   v3,
   v4,
   v5,
   v6,
   v7
};

enum struct sound_1_enable_right {
   disable,
   enable
};

enum struct sound_2_enable_right {
   disable,
   enable
};

enum struct sound_3_enable_right {
   disable,
   enable
};

enum struct sound_4_enable_right {
   disable,
   enable
};

enum struct sound_1_enable_left {
   disable,
   enable
};

enum struct sound_2_enable_left {
   disable,
   enable
};

enum struct sound_3_enable_left {
   disable,
   enable
};

enum struct sound_4_enable_left {
   disable,
   enable
};

} // namespace sound_opt

namespace detail {
template<std::uint16_t DefaultAndMask>
struct opt_base {
   constexpr void set_field(int shift_amount, int value) noexcept
   {
      const std::uint16_t base_value = value << shift_amount;
      and_mask &= ~(1 << shift_amount);
      or_mask |= base_value;
   }

   void apply_to(volatile std::uint16_t* addr) const noexcept
   {
      auto val = *addr;
      val &= and_mask;
      val |= or_mask;
      *addr = val;
   }

   std::uint16_t and_mask{DefaultAndMask};
   std::uint16_t or_mask{0x0000};
};
} // namespace detail

#define MAKE_SET(type, shift)                                 \
   constexpr self& set(MAKE_SET_NAMESPACE::type val) noexcept \
   {                                                          \
      set_field(shift, static_cast<int>(val) & 1);            \
      return *this;                                           \
   }

#define MAKE_SET2(type, shift)                                \
   constexpr self& set(MAKE_SET_NAMESPACE::type val) noexcept \
   {                                                          \
      set_field(shift, static_cast<int>(val) & 1);            \
      set_field(shift + 1, (static_cast<int>(val) >> 1) & 1); \
      return *this;                                           \
   }

#define MAKE_SET3(type, shift)                                \
   constexpr self& set(MAKE_SET_NAMESPACE::type val) noexcept \
   {                                                          \
      set_field(shift, static_cast<int>(val) & 1);            \
      set_field(shift + 1, (static_cast<int>(val) >> 1) & 1); \
      set_field(shift + 2, (static_cast<int>(val) >> 2) & 1); \
      return *this;                                           \
   }

#define MAKE_SET4(type, shift)                                \
   constexpr self& set(MAKE_SET_NAMESPACE::type val) noexcept \
   {                                                          \
      set_field(shift, static_cast<int>(val) & 1);            \
      set_field(shift + 1, (static_cast<int>(val) >> 1) & 1); \
      set_field(shift + 2, (static_cast<int>(val) >> 2) & 1); \
      set_field(shift + 3, (static_cast<int>(val) >> 3) & 1); \
      return *this;                                           \
   }

#define MAKE_SET5(type, shift)                                \
   constexpr self& set(MAKE_SET_NAMESPACE::type val) noexcept \
   {                                                          \
      set_field(shift, static_cast<int>(val) & 1);            \
      set_field(shift + 1, (static_cast<int>(val) >> 1) & 1); \
      set_field(shift + 2, (static_cast<int>(val) >> 2) & 1); \
      set_field(shift + 3, (static_cast<int>(val) >> 3) & 1); \
      set_field(shift + 4, (static_cast<int>(val) >> 4) & 1); \
      return *this;                                           \
   }

#define MAKE_SET_NAMESPACE lcd_opt

struct lcd_options : detail::opt_base<0xFFFF> {
   using self = lcd_options;

   MAKE_SET3(bg_mode, 0)
   MAKE_SET(frame_select, 4)
   MAKE_SET(oam_access_during_hblank, 5)
   MAKE_SET(obj_char_mapping, 6)
   MAKE_SET(forced_blank, 7)
   MAKE_SET(display_bg0, 8)
   MAKE_SET(display_bg1, 9)
   MAKE_SET(display_bg2, 10)
   MAKE_SET(display_bg3, 11)
   MAKE_SET(display_obj, 12)
   MAKE_SET(display_window_0, 13)
   MAKE_SET(display_window_1, 14)
   MAKE_SET(display_window_obj, 15)
};

#undef MAKE_SET_NAMESPACE

#define MAKE_SET_NAMESPACE dma_opt

// The left-out bit is the to game pak option; which has no use to me
struct dma_options : detail::opt_base<0b1111'0111'1111'1111> {
   using self = dma_options;

   MAKE_SET2(dest_addr_cntrl, 5)
   MAKE_SET2(source_addr_cntrl, 7)
   MAKE_SET(repeat, 9)
   MAKE_SET(transfer_type, 10)
   MAKE_SET2(start_timing, 12)
   MAKE_SET(irq, 14)
   MAKE_SET(enable, 15)
};

#undef MAKE_SET_NAMESPACE

#define MAKE_SET_NAMESPACE bg_opt

// Left out bits are "must be 0"
struct bg_options : detail::opt_base<0b1111'1111'1100'1111> {
   using self = bg_options;

   MAKE_SET2(priority, 0)
   MAKE_SET2(char_base_block, 2)
   MAKE_SET(mosaic, 6)
   MAKE_SET(colors_palettes, 7)
   MAKE_SET5(screen_base_block, 8)
   MAKE_SET(display_area_overflow, 13)
   MAKE_SET2(screen_size, 14)
};

#undef MAKE_SET_NAMESPACE

#define MAKE_SET_NAMESPACE obj_opt

struct obj_attr0_options : detail::opt_base<0xFFFF> {
   using self = obj_attr0_options;

   MAKE_SET(rot_scale, 8)
   MAKE_SET(double_size, 9)
   MAKE_SET(display, 9)
   MAKE_SET2(mode, 10)
   MAKE_SET(mosaic, 12)
   MAKE_SET(colors_pal, 13)
   MAKE_SET2(shape, 14)
};

struct obj_attr1_options : detail::opt_base<0xFFFF> {
   using self = obj_attr1_options;

   MAKE_SET5(rot_scale_param, 9)
   MAKE_SET(hflip, 12)
   MAKE_SET(vflip, 13)
   MAKE_SET2(size, 14)
};

struct obj_attr2_options : detail::opt_base<0xFFFF> {
   using self = obj_attr2_options;

   MAKE_SET2(priority, 10)
   MAKE_SET4(palette_num, 12)
};

#undef MAKE_SET_NAMESPACE

#define MAKE_SET_NAMESPACE timer_opt

// Can just use 0xFFFF since the unused bits don't matter
struct timer_options : detail::opt_base<0xFFFF> {
   using self = timer_options;

   MAKE_SET2(prescaler, 0);
   MAKE_SET(count_up, 2);
   MAKE_SET(irq, 6);
   MAKE_SET(timer_enable, 7);
};

#undef MAKE_SET_NAMESPACE

#define MAKE_SET_NAMESPACE sound_opt

struct gb_sound_volume_options : detail::opt_base<0xFFFF> {
   using self = gb_sound_volume_options;

   MAKE_SET3(gb_sound_volume_right, 0);
   MAKE_SET3(gb_sound_volume_left, 4);
   MAKE_SET(sound_1_enable_right, 8);
   MAKE_SET(sound_2_enable_right, 9);
   MAKE_SET(sound_3_enable_right, 10);
   MAKE_SET(sound_4_enable_right, 11);
   MAKE_SET(sound_1_enable_left, 12);
   MAKE_SET(sound_2_enable_left, 13);
   MAKE_SET(sound_3_enable_left, 14);
   MAKE_SET(sound_4_enable_left, 15);
};

struct dma_sound_mixing_options : detail::opt_base<0xFFFF> {
   using self = dma_sound_mixing_options;

   MAKE_SET2(gb_sound_volume, 0);
   MAKE_SET(dma_sound_a_volume, 2);
   MAKE_SET(dma_sound_b_volume, 3);
   MAKE_SET(dma_sound_a_right, 8);
   MAKE_SET(dma_sound_a_left, 9);
   MAKE_SET(dma_sound_a_timer, 10);
   MAKE_SET(dma_sound_b_right, 12);
   MAKE_SET(dma_sound_b_left, 13);
   MAKE_SET(dma_sound_b_timer, 14);
};

#undef MAKE_SET_NAMESPACE

#undef MAKE_SET
#undef MAKE_SET2
#undef MAKE_SET3
#undef MAKE_SET4
#undef MAKE_SET5

namespace detail {

struct preserve {};
struct dma_builder {};

} // namespace detail

inline constexpr detail::preserve preserve;

struct dma {
   constexpr dma(int num, std::uintptr_t base_addr, detail::dma_builder) noexcept
      : num{num}
      , source_addr_raw{base_addr}
      , dest_addr_raw{base_addr + 4}
      , word_count_raw{base_addr + 8}
      , control_raw{base_addr + 10}
   {}

   void set_options(detail::preserve, dma_options opt) const noexcept
   {
      opt.apply_to(control());
      // Do some error checking
      if (num == 0) {
         const auto start_timing = (opt.or_mask & 0b0011'0000'0000'0000) >> 12;
         GBA_ASSERT(start_timing != 3);
      }
   }

   void set_options(dma_options opt) const noexcept
   {
      // This _shouldn't_ be needed, but apparently it is for some reason.
      // Removing the dummy read causes this to not work, whereas it works
      // just fine with it there.  I'm completely lost on this.
      const auto dummy = *control();
      (void)dummy;
      *control() = opt.or_mask;
   }

   void set_source(volatile const void* ptr) const noexcept
   {
      const auto value = reinterpret_cast<std::uint32_t>(ptr);
      if (num == 0) {
         GBA_ASSERT(is_internal_memory(value));
      }
      *source_addr() = value;
   }

   void set_source(const void* ptr) const noexcept { set_source(const_cast<volatile const void*>(ptr)); }

   void set_destination(volatile void* ptr) const noexcept
   {
      const auto value = reinterpret_cast<std::uint32_t>(ptr);
      if (num != 3) {
         GBA_ASSERT(is_internal_memory(value));
      }
      *dest_addr() = value;
   }

   void set_destination(void* ptr) const noexcept { set_destination(const_cast<volatile void*>(ptr)); }

   void set_word_count(int num_words) const noexcept
   {
      if (num != 3) {
         GBA_ASSERT(num_words <= 0x4000);
      }
      else {
         GBA_ASSERT(num_words <= 0x10000);
      }
      *word_count() = num_words;
   }

private:
   volatile std::uint32_t* source_addr() const noexcept { return reinterpret_cast<std::uint32_t*>(source_addr_raw); }
   volatile std::uint32_t* dest_addr() const noexcept { return reinterpret_cast<std::uint32_t*>(dest_addr_raw); }
   volatile std::uint16_t* word_count() const noexcept { return reinterpret_cast<std::uint16_t*>(word_count_raw); }
   volatile std::uint16_t* control() const noexcept { return reinterpret_cast<std::uint16_t*>(control_raw); }

   int num;
   std::uintptr_t source_addr_raw;
   std::uintptr_t dest_addr_raw;
   std::uintptr_t word_count_raw;
   std::uintptr_t control_raw;
};

constexpr dma dma0{0, 0x40000B0, detail::dma_builder{}};
constexpr dma dma1{1, 0x40000BC, detail::dma_builder{}};
constexpr dma dma2{2, 0x40000C8, detail::dma_builder{}};
constexpr dma dma3{3, 0x40000D4, detail::dma_builder{}};

namespace detail {

struct lcd {
   void set_options(detail::preserve, lcd_options opt) const noexcept
   {
      volatile auto* control = reinterpret_cast<std::uint16_t*>(0x400'0000);
      opt.apply_to(control);
   }

   void set_options(lcd_options opt) const noexcept
   {
      volatile auto* control = reinterpret_cast<std::uint16_t*>(0x400'0000);
      *control = opt.or_mask;
   }
};

} // namespace detail

constexpr detail::lcd lcd;

namespace detail {

struct bg_builder {};

} // namespace detail

struct bg {
public:
   constexpr bg(int num, detail::bg_builder) noexcept : num{num} {}

   void set_options(detail::preserve, bg_options opt) const noexcept { opt.apply_to(control_addr()); }

   void set_options(bg_options opt) const noexcept { *control_addr() = opt.or_mask; }

   void set_x_scroll(int x) const noexcept { *x_scroll_addr() = x; }

   void set_y_scroll(int y) const noexcept { *y_scroll_addr() = y; }

   void set_scroll(int x, int y) const noexcept { *both_scroll_addr() = (x & 0xFFFF) | ((y & 0xFFFF) << 16); }

private:
   volatile std::uint16_t* control_addr() const noexcept
   {
      return reinterpret_cast<std::uint16_t*>(0x0400'0008 + num * 2);
   }
   volatile std::uint16_t* x_scroll_addr() const noexcept
   {
      return reinterpret_cast<std::uint16_t*>(0x0400'0010 + num * 4);
   }
   volatile std::uint16_t* y_scroll_addr() const noexcept
   {
      return reinterpret_cast<std::uint16_t*>(0x0400'0012 + num * 4);
   }

   volatile std::uint32_t* both_scroll_addr() const noexcept
   {
      return reinterpret_cast<std::uint32_t*>(0x0400'0010 + num * 4);
   }

   int num;
};

inline constexpr bg bg0{0, detail::bg_builder{}};
inline constexpr bg bg1{1, detail::bg_builder{}};
inline constexpr bg bg2{2, detail::bg_builder{}};
inline constexpr bg bg3{3, detail::bg_builder{}};

namespace detail {

struct timer_builder {};

} // namespace detail

struct timer {
public:
   constexpr timer(int num, detail::timer_builder) noexcept : num{num} {}

   void set_options(detail::preserve, timer_options opt) const noexcept { opt.apply_to(control_addr()); }
   void set_options(timer_options opt) const noexcept { *control_addr() = opt.or_mask; }

   void set_reload_count(std::uint16_t val) const noexcept { *reload_addr() = val; }

   void set_options_and_reload_count(std::uint16_t val, timer_options opt) const noexcept
   {
      *both_addr() = (opt.or_mask << 16) | val;
   }

private:
   volatile std::uint32_t* both_addr() const noexcept
   {
      return reinterpret_cast<volatile std::uint32_t*>(reload_addr());
   }
   volatile std::uint16_t* reload_addr() const noexcept
   {
      return reinterpret_cast<std::uint16_t*>(0x0400'0100 + num * 4);
   }
   volatile std::uint16_t* control_addr() const noexcept
   {
      return reinterpret_cast<std::uint16_t*>(0x0400'0102 + num * 4);
   }

   int num;
};

inline constexpr timer timer0{0, detail::timer_builder{}};
inline constexpr timer timer1{1, detail::timer_builder{}};
inline constexpr timer timer2{2, detail::timer_builder{}};
inline constexpr timer timer3{3, detail::timer_builder{}};

// Note that this must be called prior to writing to most sound registers
inline void enable_sound() noexcept
{
   volatile std::uint16_t* sound_enable = reinterpret_cast<std::uint16_t*>(0x4000084);
   *sound_enable = 0b1000'0000;
}

inline void disable_sound() noexcept
{
   volatile std::uint16_t* sound_enable = reinterpret_cast<std::uint16_t*>(0x4000084);
   *sound_enable = 0;
}

inline void set_gb_volume(gb_sound_volume_options opt) noexcept
{
   volatile std::uint16_t* sound_control_l = reinterpret_cast<std::uint16_t*>(0x0400'0000);
   *sound_control_l = opt.or_mask;
}

inline void set_dma_sound_mixing(dma_sound_mixing_options opt) noexcept
{
   volatile std::uint16_t* sound_control_h = reinterpret_cast<std::uint16_t*>(0x0400'0082);
   *sound_control_h = opt.or_mask;
}

inline std::uint32_t* fifo_a_data() noexcept { return reinterpret_cast<std::uint32_t*>(0x0400'00A0); }

inline std::uint32_t* fifo_b_data() noexcept { return reinterpret_cast<std::uint32_t*>(0x0400'00A4); }

inline std::uint16_t current_scanline() noexcept
{
   volatile std::uint16_t* cur_scanline = reinterpret_cast<std::uint16_t*>(0x4000006);
   return *cur_scanline;
}

inline volatile std::uint16_t* bg_char_loc16(bg_opt::char_base_block opt) noexcept
{
   return reinterpret_cast<volatile std::uint16_t*>(0x600'0000 + 0x4000 * static_cast<int>(opt));
}

inline volatile std::uint32_t* bg_char_loc32(bg_opt::char_base_block opt) noexcept
{
   return reinterpret_cast<volatile std::uint32_t*>(0x600'0000 + 0x4000 * static_cast<int>(opt));
}

inline volatile std::uint16_t* bg_char_tile_loc16(int tile_no) noexcept
{
   return reinterpret_cast<volatile std::uint16_t*>(0x600'0000 + 32 * tile_no);
}

inline volatile std::uint32_t* bg_char_tile_loc32(int tile_no) noexcept
{
   return reinterpret_cast<volatile std::uint32_t*>(0x600'0000 + 32 * tile_no);
}

inline volatile std::uint16_t* bg_screen_loc16(bg_opt::screen_base_block opt) noexcept
{
   return reinterpret_cast<volatile std::uint16_t*>(0x600'0000 + 0x800 * static_cast<int>(opt));
}

inline volatile std::uint32_t* bg_screen_loc32(bg_opt::screen_base_block opt) noexcept
{
   return reinterpret_cast<volatile std::uint32_t*>(0x600'0000 + 0x800 * static_cast<int>(opt));
}

inline volatile std::uint16_t* bg_palette_addr16(int num) noexcept
{
   return reinterpret_cast<volatile std::uint16_t*>(0x500'0000 + 32 * num);
}

inline volatile std::uint32_t* bg_palette_addr32(int num) noexcept
{
   return reinterpret_cast<volatile std::uint32_t*>(0x500'0000 + 32 * num);
}

inline volatile std::uint16_t* obj_palette_addr16(int num) noexcept
{
   return reinterpret_cast<volatile std::uint16_t*>(0x500'0200 + 32 * num);
}

inline volatile std::uint32_t* obj_palette_addr32(int num) noexcept
{
   return reinterpret_cast<volatile std::uint32_t*>(0x500'0200 + 32 * num);
}

inline volatile std::uint16_t* base_obj_tile_addr16(lcd_opt::bg_mode bg_mode) noexcept
{
   const auto bg_mode_raw = static_cast<int>(bg_mode);
   if (bg_mode_raw == 0 || bg_mode_raw == 1 || bg_mode_raw == 2) {
      return reinterpret_cast<volatile std::uint16_t*>(0x601'0000);
   }
   return reinterpret_cast<volatile std::uint16_t*>(0x601'4000);
}

inline volatile std::uint32_t* base_obj_tile_addr32(lcd_opt::bg_mode bg_mode) noexcept
{
   const auto bg_mode_raw = static_cast<int>(bg_mode);
   if (bg_mode_raw == 0 || bg_mode_raw == 1 || bg_mode_raw == 2) {
      return reinterpret_cast<volatile std::uint32_t*>(0x601'0000);
   }
   return reinterpret_cast<volatile std::uint32_t*>(0x601'4000);
}

inline volatile std::uint16_t* obj_tile_addr16(int tile_num) noexcept
{
   const auto base_loc = base_obj_tile_addr16(lcd_opt::bg_mode{0});
   return base_loc + tile_num * 16;
}

inline volatile std::uint32_t* obj_tile_addr32(int tile_num) noexcept
{
   const auto base_loc = base_obj_tile_addr32(lcd_opt::bg_mode{0});
   return base_loc + tile_num * 8;
}

struct obj {
public:
   constexpr explicit obj(int num) noexcept : num{num}
   {
      GBA_ASSERT(num >= 0);
      GBA_ASSERT(num < 128);
   }

   void set_y(int y) const noexcept
   {
      auto val = *attr0_addr();
      val &= 0b1111'1111'0000'0000;
      val |= 0b0000'0000'1111'1111 & y;
      *attr0_addr() = val;
   }

   void set_x(int x) const noexcept
   {
      auto val = *attr1_addr();
      val &= 0b1111'1110'0000'0000;
      val |= 0b0000'0001'1111'1111 & x;
      *attr1_addr() = val;
   }

   void set_tile(int tile) const noexcept
   {
      GBA_ASSERT(tile >= 0 && tile < 1024);
      auto val = *attr2_addr();
      val &= 0b1111'1100'0000'0000;
      val |= tile;
      *attr2_addr() = val;
   }

   void set_loc(int x, int y) const noexcept
   {
      set_x(x);
      set_y(y);
   }

   // TODO: Probably try and come up with better names for these
   //       It's difficult to remember which options are where
   //       I don't know if there's a better way to do it though

   void set_attr0(obj_attr0_options opt) const noexcept { opt.apply_to(attr0_addr()); }

   void set_attr1(obj_attr1_options opt) const noexcept { opt.apply_to(attr1_addr()); }

   void set_attr2(obj_attr2_options opt) const noexcept { opt.apply_to(attr2_addr()); }

   void set_y_and_attr0(int y, obj_attr0_options opt) const noexcept
   {
      *attr0_addr() = (y & 0b0000'0000'1111'1111) | opt.or_mask;
   }

   void set_y_and_attr0(detail::preserve, int y, obj_attr0_options opt) const noexcept
   {
      set_y(y);
      opt.apply_to(attr0_addr());
   }

   void set_x_and_attr1(int x, obj_attr1_options opt) const noexcept
   {
      *attr1_addr() = (x & 0b0000'0001'1111'1111) | opt.or_mask;
   }

   void set_x_and_attr1(detail::preserve, int x, obj_attr1_options opt) const noexcept
   {
      set_x(x);
      opt.apply_to(attr1_addr());
   }

   void set_tile_and_attr2(int tile, obj_attr2_options opt) const noexcept
   {
      GBA_ASSERT(tile >= 0 && tile < 1024);
      *attr2_addr() = tile | opt.or_mask;
   }

   void set_tile_and_attr2(detail::preserve, int tile, obj_attr2_options opt) const noexcept
   {
      set_tile(tile);
      opt.apply_to(attr2_addr());
   }

private:
   int num;

   inline volatile std::uint16_t* attr0_addr() const noexcept
   {
      return reinterpret_cast<volatile std::uint16_t*>(0x700'0000 + 0x08 * num);
   };
   inline volatile std::uint16_t* attr1_addr() const noexcept
   {
      return reinterpret_cast<volatile std::uint16_t*>(0x700'0002 + 0x08 * num);
   };
   inline volatile std::uint16_t* attr2_addr() const noexcept
   {
      return reinterpret_cast<volatile std::uint16_t*>(0x700'0004 + 0x08 * num);
   };
};

inline volatile std::uint32_t*
   dma3_copy(const std::uint32_t* start, const std::uint32_t* end, volatile std::uint32_t* dest) noexcept
{
   using namespace gba::dma_opt;
   gba::dma3.set_source(start);
   gba::dma3.set_destination(dest);
   gba::dma3.set_word_count(end - start);
   gba::dma3.set_options(gba::dma_options{}
                            .set(source_addr_cntrl::increment)
                            .set(dest_addr_cntrl::increment)
                            .set(repeat::off)
                            .set(transfer_type::bits_32)
                            .set(start_timing::immediate)
                            .set(irq::disable)
                            .set(enable::on));
   return dest + (end - start);
}

inline std::uint32_t* dma3_copy(const std::uint32_t* start, const std::uint32_t* end, std::uint32_t* dest) noexcept
{
   return const_cast<std::uint32_t*>(dma3_copy(start, end, const_cast<volatile std::uint32_t*>(dest)));
}

inline volatile std::uint16_t*
   dma3_copy(const std::uint16_t* start, const std::uint16_t* end, volatile std::uint16_t* dest) noexcept
{
   using namespace gba::dma_opt;
   gba::dma3.set_source(start);
   gba::dma3.set_destination(dest);
   gba::dma3.set_word_count(end - start);
   gba::dma3.set_options(gba::dma_options{}
                            .set(source_addr_cntrl::increment)
                            .set(dest_addr_cntrl::increment)
                            .set(repeat::off)
                            .set(transfer_type::bits_16)
                            .set(start_timing::immediate)
                            .set(irq::disable)
                            .set(enable::on));
   return dest + (end - start);
}

inline std::uint16_t* dma3_copy(const std::uint16_t* start, const std::uint16_t* end, std::uint16_t* dest) noexcept
{
   return const_cast<std::uint16_t*>(dma3_copy(start, end, const_cast<volatile std::uint16_t*>(dest)));
}

// TODO: Make these work; for some reason they seem to pull random garbage rather than the expected value...
// inline void dma3_fill(volatile std::uint32_t* start, volatile std::uint32_t* end, std::uint32_t value) noexcept
// {
//    using namespace gba::dma_opt;
//    gba::dma3.set_source(&value);
//    gba::dma3.set_destination(start);
//    gba::dma3.set_word_count(end - start);
//    gba::dma3.set_options(gba::dma_options{}
//                             .set(source_addr_cntrl::fixed)
//                             .set(dest_addr_cntrl::increment)
//                             .set(repeat::off)
//                             .set(transfer_type::bits_32)
//                             .set(start_timing::immediate)
//                             .set(irq::disable)
//                             .set(enable::on));
// }

// inline void dma3_fill(std::uint32_t* start, std::uint32_t* end, std::uint32_t value) noexcept
// {
//    dma3_fill(const_cast<volatile std::uint32_t*>(start), const_cast<volatile std::uint32_t*>(end), value);
// }

// inline void dma3_fill(volatile std::uint16_t* start, volatile std::uint16_t* end, std::uint16_t value) noexcept
// {
//    using namespace gba::dma_opt;
//    gba::dma3.set_source(&value);
//    gba::dma3.set_destination(start);
//    gba::dma3.set_word_count(end - start);
//    gba::dma3.set_options(gba::dma_options{}
//                             .set(source_addr_cntrl::fixed)
//                             .set(dest_addr_cntrl::increment)
//                             .set(repeat::off)
//                             .set(transfer_type::bits_16)
//                             .set(start_timing::immediate)
//                             .set(irq::disable)
//                             .set(enable::on));
// }

// inline void dma3_fill(std::uint16_t* start, std::uint16_t* end, std::uint16_t value) noexcept
// {
//    dma3_fill(const_cast<volatile std::uint16_t*>(start), const_cast<volatile std::uint16_t*>(end), value);
// }

struct keypad_status {
   void update()
   {
      raw_val_prev = raw_val;
      raw_val = *(volatile std::uint16_t*)(0x4000130);
   }

   // TODO: Better name?
   // Pressed series only returns true if the key is newly pressed

   bool a_pressed() const noexcept { return pressed_impl(0); }
   bool b_pressed() const noexcept { return pressed_impl(1); }
   bool select_pressed() const noexcept { return pressed_impl(2); }
   bool start_pressed() const noexcept { return pressed_impl(3); }
   bool right_pressed() const noexcept { return pressed_impl(4); }
   bool left_pressed() const noexcept { return pressed_impl(5); }
   bool up_pressed() const noexcept { return pressed_impl(6); }
   bool down_pressed() const noexcept { return pressed_impl(7); }
   bool r_pressed() const noexcept { return pressed_impl(8); }
   bool l_pressed() const noexcept { return pressed_impl(9); }

   bool a_held() const noexcept { return held_impl(0); }
   bool b_held() const noexcept { return held_impl(1); }
   bool select_held() const noexcept { return held_impl(2); }
   bool start_held() const noexcept { return held_impl(3); }
   bool right_held() const noexcept { return held_impl(4); }
   bool left_held() const noexcept { return held_impl(5); }
   bool up_held() const noexcept { return held_impl(6); }
   bool down_held() const noexcept { return held_impl(7); }
   bool r_held() const noexcept { return held_impl(8); }
   bool l_held() const noexcept { return held_impl(9); }

   bool soft_reset_buttons_held() const noexcept { return a_held() && b_held() && start_held() && select_held(); }

private:
   bool prev_right_held() const noexcept { return prev_held(4); }
   bool prev_left_held() const noexcept { return prev_held(5); }
   bool prev_up_held() const noexcept { return prev_held(6); }
   bool prev_down_held() const noexcept { return prev_held(7); }

   bool pressed_impl(int bit_no) const noexcept
   {
      const std::uint16_t mask = 1 << bit_no;
      // if previously not pressed but now pressed
      return (((raw_val_prev & mask) != 0)) && ((raw_val & mask) == 0);
   }

   bool prev_held(int bit_no) const noexcept
   {
      const std::uint16_t mask = 1 << bit_no;
      return (raw_val_prev & mask) == 0;
   }

   bool held_impl(int bit_no) const noexcept
   {
      const std::uint16_t mask = 1 << bit_no;
      return (raw_val & mask) == 0;
   }

   std::uint16_t raw_val_prev{0xFFFF};
   std::uint16_t raw_val{0xFFFF};
};

enum struct interrupt_flag : std::uint16_t {
   lcd_v_blank = 0b0000'0000'0000'0001,
   lcd_h_blank = 0b0000'0000'0000'0010,
   lcd_v_counter_match = 0b0000'0000'0000'0100,
   timer_0_overflow = 0b0000'0000'0000'1000,
   timer_1_overflow = 0b0000'0000'0001'0000,
   timer_2_overflow = 0b0000'0000'0010'0000,
   timer_3_overflow = 0b0000'0000'0100'0000,
   serial_communication = 0b0000'0000'1000'0000,
   dma0 = 0b0000'0001'0000'0000,
   dma1 = 0b0000'0010'0000'0000,
   dma2 = 0b0000'0100'0000'0000,
   dma3 = 0b0000'1000'0000'0000,
   keypad = 0b0001'0000'0000'0000
};

inline interrupt_flag operator|(interrupt_flag lhs, interrupt_flag rhs) noexcept
{
   return static_cast<interrupt_flag>(static_cast<std::uint16_t>(lhs) | static_cast<std::uint16_t>(rhs));
}

inline std::uint16_t operator&(interrupt_flag lhs, interrupt_flag rhs) noexcept
{
   return static_cast<std::uint16_t>(lhs) & static_cast<std::uint16_t>(rhs);
}

// This must be called first to enable interrupts in general
inline void master_enable_interrupts() noexcept
{
   volatile std::uint32_t* master_interrupt_enable = reinterpret_cast<std::uint32_t*>(0x0400'0208);
   *master_interrupt_enable = 1;
}

inline void master_disable_interrupts() noexcept
{
   volatile std::uint32_t* master_interrupt_enable = reinterpret_cast<std::uint32_t*>(0x0400'0208);
   *master_interrupt_enable = 0;
}

inline void enable_interrupts(interrupt_flag flag) noexcept
{
   volatile std::uint16_t* interrupt_enable = reinterpret_cast<std::uint16_t*>(0x0400'0200);
   *interrupt_enable = static_cast<std::uint16_t>(flag);
}

inline void acknowledge_interrupts(interrupt_flag flag) noexcept
{
   volatile std::uint16_t* interrupt_acknowledge = reinterpret_cast<std::uint16_t*>(0x0400'0202);
   *interrupt_acknowledge = static_cast<std::uint16_t>(flag);
}

inline interrupt_flag get_occurred_interrupts() noexcept
{
   volatile std::uint16_t* interrupts_occurred_loc = reinterpret_cast<std::uint16_t*>(0x0400'0202);
   return static_cast<interrupt_flag>(*interrupts_occurred_loc);
}

inline bool in_vblank() noexcept { return *(volatile std::uint16_t*)(0x4000004) & 1; }

constexpr std::uint16_t make_tile(int tile_num, int palette_num, obj_opt::vflip vflip, obj_opt::hflip hflip) noexcept
{
   GBA_ASSERT(palette_num >= 0 && palette_num < 16 && tile_num < 1024);
   return tile_num | (std::to_underlying(hflip) << 10) | (std::to_underlying(vflip) << 11) | (palette_num << 12);
}

consteval std::uint16_t make_gba_color(std::uint8_t r, std::uint8_t g, std::uint8_t b) noexcept
{
   constexpr auto conv = [](std::uint8_t val) -> std::uint8_t {
      constexpr auto low_val = 0;
      return std::round((31 - low_val) * val / 255.0);
   };

   return (conv(b) << 10) | (conv(g) << 5) | conv(r);
}

// This reduces the wait cycles to a minimum and enables prefetch
// It sets SRAM wait cycles to the max because that's what's recommended in GBATEK
inline void set_fast_mode() noexcept
{
   const auto ptr = reinterpret_cast<volatile std::uint16_t*>(0x400'0204);
   *ptr = 0b0100'0110'1101'1011;
}

// Soft resets
[[noreturn]] inline void soft_reset() noexcept
{
   asm(".thumb_func\nswi 0");
   std::unreachable();
}

inline volatile std::uint8_t* sram_addr() noexcept { return reinterpret_cast<volatile std::uint8_t*>(0xE00'0000); }

using interrupt_func_ptr = void (*)() noexcept;

namespace detail {

inline interrupt_func_ptr interrupt_impl = nullptr;

// There is an interrupt attribute, but lacking it seems fine while having it caused crashes...?
[[gnu::target("arm")]] inline void interrupt_handler() noexcept
{
   GBA_ASSERT(interrupt_impl && "Interrupt handler not set!");
   interrupt_impl();
}

} // namespace detail

inline void set_interrupt_handler(interrupt_func_ptr handler) noexcept
{
   volatile interrupt_func_ptr* interrupt_ptr = reinterpret_cast<interrupt_func_ptr*>(0x3007FFC);
   *interrupt_ptr = detail::interrupt_handler;
   detail::interrupt_impl = handler;
}

// TODO: Make this more robust instead of only allowing it to generate vblank interrupts
inline void enable_vblank_interrupts() noexcept
{
   volatile std::uint16_t* lcd_interrupt_control = reinterpret_cast<std::uint16_t*>(0x0400'0004);
   *lcd_interrupt_control = 0b0000'0000'0000'1000;
}

// TODO: Rewrite all of these with a fixed point class
consteval std::uint16_t float_to_rot_scale_fixed(double f) noexcept
{
   const auto max_fraction = 0b0'0000000'11111111;
   const auto max_integer = 0b0'1111111'00000000 >> 8;
   const bool is_negative = f < 0.0;
   double integral;
   const auto fraction = std::abs(std::modf(f, &integral));
   const auto frac_part = std::clamp(static_cast<int>(fraction * (max_fraction + 1)), 0, max_fraction);
   const auto int_part = std::clamp(static_cast<int>(std::abs(integral)), 0, max_integer);
   const auto ret_val = (int_part << 8) | frac_part;
   return is_negative ? ~ret_val : ret_val;
}

struct rot_scale_params {
   union {
      std::uint16_t a;
      std::uint16_t dx;
   };
   union {
      std::uint16_t b;
      std::uint16_t dmx;
   };
   union {
      std::uint16_t c;
      std::uint16_t dy;
   };
   union {
      std::uint16_t d;
      std::uint16_t dmy;
   };
};

inline void set_obj_rot_scale(int num, const rot_scale_params& params) noexcept
{
   GBA_ASSERT(num >= 0 && num < 32);
   // We divide by 2 since we're using std::uint16_t
   constexpr auto offset_per_num = 0x20 / 2;
   volatile std::uint16_t* const param_locs[]{
      reinterpret_cast<std::uint16_t*>(0x07000006),
      reinterpret_cast<std::uint16_t*>(0x0700000E),
      reinterpret_cast<std::uint16_t*>(0x07000016),
      reinterpret_cast<std::uint16_t*>(0x0700001E),
   };
   const auto write_loc = [&](int i) noexcept -> volatile std::uint16_t*
   {
      return param_locs[i] + offset_per_num * num;
   };
   *write_loc(0) = params.a;
   *write_loc(1) = params.b;
   *write_loc(2) = params.c;
   *write_loc(3) = params.d;
}

} // namespace gba

#endif
