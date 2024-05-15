#include "save_data.hpp"

#include "gba.hpp"

namespace {

volatile std::uint8_t* file_addr(int file_no) noexcept
{
   GBA_ASSERT(file_no > 0 && file_no < num_files);
   return gba::sram_addr() + sizeof(global_save_data) + file_no * sizeof(save_data);
}

} // end anonymous namespace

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
