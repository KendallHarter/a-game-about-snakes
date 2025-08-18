cmake_minimum_required(VERSION 3.20)

project(a_game_about_snakes_proj)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED TRUE)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options($<$<CONFIG:Release>:-s>)
add_link_options($<$<CONFIG:Release>:-flto>)

# Make debug build usable
add_compile_options($<$<CONFIG:Debug>:-Og>)

# We're always going to be GCC based so can just add these
# Disable ABI change warnings because we don't care about them
# Using add_compile_options doesn't seem to work right...?
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic -Wno-psabi")

######################
# External programs
######################

find_program(ASEPRITE_LOC aseprite PATHS "${CMAKE_CURRENT_SOURCE_DIR}/tools/bin")

if ("${ASEPRITE_LOC}" STREQUAL "ASEPRITE_LOC-NOTFOUND")
   message(FATAL_ERROR "Aseprite does not seem to exist; was prepare_build.sh run?")
endif()

find_program(CREATE_HUFFMAN_TREE_LOC create_huffman_tree PATHS "${CMAKE_CURRENT_SOURCE_DIR}/tools/bin")

if ("${CREATE_HUFFMAN_TREE_LOC}" STREQUAL "CREATE_HUFFMAN_TREE_LOC-NOTFOUND")
   message(FATAL_ERROR "Create Huffman Tree does not seem to exist; was prepare_build.sh run?")
endif()

find_program(MUSESCORE_LOC mscore PATHS "${CMAKE_CURRENT_SOURCE_DIR}/tools/bin")

if ("${MUSESCORE_LOC}" STREQUAL "MUSESCORE_LOC-NOTFOUND")
   message(FATAL_ERROR "MuseScore does not seem to exist; was prepare_build.sh run?")
endif()

find_package(Python3 COMPONENTS Interpreter REQUIRED)

# Test to see if cv2 is installed and error if not
foreach(lib "cv2" "PIL")
   execute_process(
      COMMAND "${Python3_EXECUTABLE}" -c "import ${lib}"
      RESULT_VARIABLE python_lib_installed
      OUTPUT_QUIET
      ERROR_QUIET
   )

   if (NOT ${python_lib_installed} EQUAL 0)
      message(FATAL_ERROR "${lib} must be installed for Python3!")
   endif()
endforeach()

##########################
# Functions and macros
##########################

# Command to output .gba files from compiled binaries
function(fix_gba_target target)
   add_custom_command(TARGET "${target}" POST_BUILD
      COMMAND "${DEVKITARM_OBJCOPY}" -O binary "$<TARGET_FILE:${target}>" "$<TARGET_FILE:${target}>.gba"
      COMMAND "${DEVKITPRO_GBAFIX}" "$<TARGET_FILE:${target}>.gba" > /dev/null
      # I don't know why but this (which seems like it should be required) breaks the generator
      # BYPRODUCTS "$<TARGET_FILE:${target}>.gba"
      VERBATIM
   )
endfunction()

# This generally shouldn't be called directly, it is used by process_animation
# and process_paletted_image
function(process_paletted_image_inner palette_loc input_loc output_name)
   add_custom_command(
      OUTPUT "${output_name}"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_paletted_image.py"
         "${palette_loc}"
         "${input_loc}"
         "${output_name}"
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_paletted_image.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
         "${palette_loc}"
         "${input_loc}"
      VERBATIM
   )
endfunction()

function(process_paletted_image image_name palette_name)
   process_paletted_image_inner(
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/${palette_name}/palette.png"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/${palette_name}/${image_name}.png"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}.hpp"
   )
   add_custom_target("${image_name}"
      DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}.hpp"
   )
endfunction()

function(process_animation animation_name #[[input_dirs...]])
   # Mark that the configuration step needs to be rerun if the input animation file changes
   set_property(
      DIRECTORY
      APPEND
      PROPERTY CMAKE_CONFIGURE_DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/animations/${animation_name}.yaml"
   )

   # Set up list of outputs and arguments to pass to Python
   foreach(input ${ARGN})
      # Extract last part of path
      string(REPLACE "/" ";" temp_input "${input}")
      list(GET temp_input -1 input_name)
      list(GET temp_input 0 palette_dir)

      # Keep track of palette directories as well
      list(APPEND input_names "${input_name}")
      list(APPEND palette_dirs "${palette_dir}")

      list(APPEND input_dirs "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/${input}")

      list(APPEND output_files "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${input_name}/${input_name}_${animation_name}.png")
      list(APPEND output_files "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${input_name}/${input_name}_${animation_name}.json")
      list(APPEND image_files "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${input_name}_${animation_name}.hpp")

      # Input location then output location
      list(APPEND python_args "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/${input}")
      list(APPEND python_args "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${input_name}/")
   endforeach()

   execute_process(
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/get_animation_deps.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/animations/${animation_name}.yaml"
         ${input_dirs}
      OUTPUT_VARIABLE anim_depends
      COMMAND_ERROR_IS_FATAL ANY
   )

   add_custom_command(
      OUTPUT ${output_files}
      OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${animation_name}.hpp"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_animation.py"
         "${ASEPRITE_LOC}"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/animations/${animation_name}.yaml"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${animation_name}.hpp"
         ${python_args}
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_animation.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/animations/${animation_name}.yaml"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
         ${anim_depends}
      VERBATIM
   )

   # Loop through the inputs and palette directories
   list(LENGTH input_names num_dirs_plus_1)
   math(EXPR num_dirs "${num_dirs_plus_1} - 1")
   foreach(i RANGE ${num_dirs})
      list(GET input_names ${i} input_name)
      list(GET palette_dirs ${i} palette_dir)
      process_paletted_image_inner(
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/${palette_dir}/palette.png"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${input_name}/${input_name}_${animation_name}.png"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${input_name}_${animation_name}.hpp"
      )
   endforeach()

   add_custom_target("${animation_name}"
      DEPENDS
         ${output_files}
         ${image_files}
   )
endfunction()

function(process_palette_loc palette_loc output_loc palette_name)
   add_custom_command(
      OUTPUT "${output_loc}"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_palette.py"
         "${palette_loc}"
         "${output_loc}"
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_palette.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
         "${palette_loc}"
      VERBATIM
   )

   add_custom_target("${palette_name}"
      DEPENDS "${output_loc}"
   )
endfunction()

function(process_palette palette_name)
   process_palette_loc(
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/${palette_name}/palette.png"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${palette_name}.hpp"
      "${palette_name}"
   )
endfunction()

function(process_music music_name)
   add_custom_command(
      OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${music_name}.hpp"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated/music/"
      COMMAND "${CMAKE_COMMAND}" -E echo
         "[{"
            "'\"in\":\"${CMAKE_CURRENT_SOURCE_DIR}/assets/music/${music_name}/${music_name}.mscz\",'"
            "'\"out\":\"${CMAKE_CURRENT_BINARY_DIR}/generated/music/${music_name}.musicxml\"'"
         "}]"
         > "${CMAKE_CURRENT_BINARY_DIR}/generated/music/${music_name}_conversion.json"
      COMMAND "${MUSESCORE_LOC}" -j "${CMAKE_CURRENT_BINARY_DIR}/generated/music/${music_name}_conversion.json"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_song.py"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/music/${music_name}.musicxml"
         "meta_data"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${music_name}.hpp"
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/music/${music_name}/${music_name}.mscz"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_song.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
   )

   add_custom_target("${music_name}"
      DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${music_name}.hpp"
   )
endfunction()

function(process_map map_name)
   add_custom_command(
      OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${map_name}.hpp"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_map.py"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/events.json"
         "128"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/maps/${map_name}.json"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${map_name}.hpp"
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/maps/${map_name}.json"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_map.py"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/events.json"
      VERBATIM
   )

   add_custom_target("${map_name}"
      DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${map_name}.hpp"
   )
endfunction()

function(process_screen screen_name)
   add_custom_command(
      OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${screen_name}.hpp"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_screen.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/screens/${screen_name}.json"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${screen_name}.hpp"
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_screen.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/screens/${screen_name}.json"
      VERBATIM
   )

   add_custom_target("${screen_name}"
      DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${screen_name}.hpp"
   )
endfunction()

function(process_bitmap_image image_name)
   add_custom_command(
      OUTPUT
         "${CMAKE_CURRENT_BINARY_DIR}/generated/bitmaps/${image_name}_raw"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}.hpp"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/bitmap_to_raw.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/bitmaps/${image_name}.png"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/bitmaps/${image_name}_raw"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/data_to_c_array.py"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/bitmaps/${image_name}_raw"
         "bitmap_${image_name}"
         "32"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}.hpp"
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/bitmap_to_raw.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/data_to_c_array.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/bitmaps/${image_name}.png"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
      VERBATIM
   )

   add_custom_target("${image_name}"
      DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}.hpp"
   )
endfunction()

function(process_256_color_bitmap_image image_name)
   add_custom_command(
      OUTPUT
         "${CMAKE_CURRENT_BINARY_DIR}/generated/bitmaps/${image_name}_image_raw"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/bitmaps/${image_name}_palette_raw"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}.hpp"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}_palette.hpp"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/bitmap_256_colors_to_raw.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/bitmaps/${image_name}.png"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/bitmaps/${image_name}_image_raw"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/bitmaps/${image_name}_palette_raw"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/data_to_c_array.py"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/bitmaps/${image_name}_image_raw"
         "bitmap_${image_name}"
         "32"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}.hpp"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/data_to_c_array.py"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/bitmaps/${image_name}_palette_raw"
         "palette_${image_name}"
         "16"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}_palette.hpp"
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/bitmap_256_colors_to_raw.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/data_to_c_array.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/bitmaps/${image_name}.png"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
      VERBATIM
   )

   add_custom_target("${image_name}"
      DEPENDS
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}.hpp"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${image_name}_palette.hpp"
   )
endfunction()

function(process_paletted_image_list image_list dir_name image_name)
   set(outputs "")
   foreach(image ${image_list})
      set(graphic_output "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${dir_name}/${image}.hpp")
      set(palette_output "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${dir_name}/${image}_pal.hpp")

      process_paletted_image_inner(
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/${dir_name}/${image}/palette.png"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/${dir_name}/${image}/${image_name}.png"
         "${graphic_output}"
      )

      process_palette_loc(
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/${dir_name}/${image}/palette.png"
         "${palette_output}"
         "${image}_palette"
      )

      LIST(APPEND outputs "${graphic_output}" "${palette_output}")
   endforeach()

   add_custom_target("${dir_name}"
      DEPENDS ${outputs}
   )
endfunction()

# Battle Animation Processing
function(process_battle_animation anim_name)
   file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${anim_name}/")
   configure_file(
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/battle_animations/${anim_name}/palette.png"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${anim_name}/palette.png"
      COPYONLY
   )

   add_custom_command(
      COMMAND
         "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_battle_animation.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/battle_animations/${anim_name}/anim.json"
         "${anim_name}"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/"
         "${anim_name}_graphic"
         "${anim_name}_palette"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${anim_name}/graphic.png"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${anim_name}.hpp"
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_battle_animation.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/battle_animations/${anim_name}/anim.json"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
      OUTPUT
         "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${anim_name}/graphic.png"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${anim_name}.hpp"
      VERBATIM
   )

   process_paletted_image_inner(
      "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${anim_name}/palette.png"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${anim_name}/graphic.png"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${dir_name}/${anim_name}_graphic.hpp"
   )

   process_palette_loc(
      "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${anim_name}/palette.png"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${dir_name}/${anim_name}_palette.hpp"
      "${anim_name}_palette"
   )

   add_custom_target("battle_anim_${anim_name}_first_step"
      DEPENDS
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${anim_name}.hpp"
   )

   add_custom_target("battle_anim_${anim_name}"
      DEPENDS
         "battle_anim_${anim_name}_first_step"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${dir_name}/${anim_name}_graphic.hpp"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${dir_name}/${anim_name}_palette.hpp"
   )
endfunction()

############################
# Main build instructions
############################

# Some generators (e.g., make) require the directories to exist prior to running the commands,
# rather than creating the directories that things are output to
# So, create all the common directories ahead of time
foreach(dir
   "bitmaps"
   "events"
   "graphics"
   "music"
   "headers/generated/enemy_graphics"
   "headers/generated/battle_screens"
   "headers/generated/battle_backgrounds"
   "downloads"
   "samples_wav"
)
   file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated/${dir}")
endforeach()

# Process skills
set_property(
   DIRECTORY
   APPEND
   PROPERTY CMAKE_CONFIGURE_DEPENDS
   "${CMAKE_CURRENT_SOURCE_DIR}/assets/skills.yaml"
)

execute_process(
   COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/get_skills_anim_deps.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/"
   OUTPUT_VARIABLE skill_anim_deps
   COMMAND_ERROR_IS_FATAL ANY
)

foreach(anim ${skill_anim_deps})
   list(APPEND anim_output_names "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${anim}.hpp")
endforeach()

add_custom_command(
   OUTPUT
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/skills.hpp"
   COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_skills.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/skills.hpp"
   DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_skills.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/skills.yaml"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
      ${anim_output_names}
   VERBATIM
)

add_custom_target(skills
   DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/skills.hpp"
)

# Process battles
add_custom_command(
   OUTPUT
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/battles.hpp"
   COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_battles.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/battles.hpp"
   DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_battles.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/enemies.yaml"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/battles.yaml"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/skills.yaml"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
      skills
   VERBATIM
)

add_custom_target(battles
   DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/battles.hpp"
)

# Process events
function(process_maps #[[map_list...]])
   set(map_filename_list "")
   foreach(map ${ARGV})
      process_map(${map})
      list(APPEND map_filename_list "${CMAKE_CURRENT_SOURCE_DIR}/assets/maps/${map}.json")
   endforeach()

   add_custom_command(
      OUTPUT
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/maps_by_index.hpp"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/create_maps_by_index.py"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/maps_by_index.hpp"
         ${ARGV}
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/create_maps_by_index.py"
         ${ARGV}
      VERBATIM
   )

   add_custom_command(
      OUTPUT
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/events.hpp"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/events.json"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_events.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/events.yaml"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/events.hpp"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/events.json"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/font_width.json"
         ${ARGV}
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/events.yaml"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_events.py"
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/battles.yaml"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/font_width.json"
         ${map_filename_list}
      VERBATIM
   )

   add_custom_target(events
      DEPENDS
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/events.hpp"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/maps_by_index.hpp"
         battles
   )
endfunction()

# Sample processing functions
function(process_sample sample_name start_loop_sample end_loop_sample base_midi_note output_name)
   add_custom_command(
      OUTPUT
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${output_name}.hpp"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_sample.py"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/samples_wav/${sample_name}.wav"
         "${start_loop_sample}"
         "${end_loop_sample}"
         "${base_midi_note}"
         "${output_name}"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${output_name}.hpp"
      DEPENDS
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_sample.py"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/samples_wav/${sample_name}.wav"
      VERBATIM
   )

   add_custom_target("${output_name}"
      DEPENDS
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${output_name}.hpp"
   )
endfunction()

# Process enemy graphics
execute_process(
   COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/get_enemy_graphic_deps.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets"
   OUTPUT_VARIABLE enemy_graphics_list
   COMMAND_ERROR_IS_FATAL ANY
)

set_property(
   DIRECTORY
   APPEND
   PROPERTY CMAKE_CONFIGURE_DEPENDS
   "${CMAKE_CURRENT_SOURCE_DIR}/assets/enemies.yaml"
)

process_paletted_image_list("${enemy_graphics_list}" enemy_graphics "sprite")

# Process battle backgrounds
execute_process(
   COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/get_battle_background_deps.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets"
   OUTPUT_VARIABLE battle_background_list
   COMMAND_ERROR_IS_FATAL ANY
)

set_property(
   DIRECTORY
   APPEND
   PROPERTY CMAKE_CONFIGURE_DEPENDS
   "${CMAKE_CURRENT_SOURCE_DIR}/assets/battles.yaml"
)

process_paletted_image_list("${battle_background_list}" battle_backgrounds "background")

# Generate enemy ai get args stuff
add_custom_command(
   OUTPUT
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/enemy_ai_get_args.hpp"
   COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_ai_get_args.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/enemy_ai_get_args.hpp"
   DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/generate_ai_get_args.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/skills.yaml"
   VERBATIM
)

add_custom_target(enemy_ai_get_args
   DEPENDS
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/enemy_ai_get_args.hpp"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/skills.hpp"
)

# Generate font width stuff
add_custom_command(
   OUTPUT
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/font_width.hpp"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/font_width.json"
   COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/calc_font_width.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/bg_pal0/variable_width_font.png"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/bg_pal0/palette.png"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/font_width.hpp"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/font_width.json"
   DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/calc_font_width.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/font_mapping.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/bg_pal0/variable_width_font.png"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/bg_pal0/palette.png"
   VERBATIM
)

add_custom_target(generate_font_width
   DEPENDS
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/font_width.hpp"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/font_width.json"
)

# Download samples (& license) and extract them
file(DOWNLOAD http://ftp.osuosl.org/pub/musescore/soundfont/MuseScore_General/MuseScore_General.sf2
   "${CMAKE_CURRENT_BINARY_DIR}/generated/downloads/MuseScore_General.sf2"
   SHOW_PROGRESS
   EXPECTED_HASH SHA512=7f50535e923afbaee3182e21619da4dc5fd18bf0aac928b0905df5fa638e265a2171c347f8e5309fed4ff239895f71c95f6abe9684a00c1b7f8dce55d8351f4c
)

file(DOWNLOAD http://ftp.osuosl.org/pub/musescore/soundfont/MuseScore_General/MuseScore_General_License.md
   "${CMAKE_CURRENT_BINARY_DIR}/generated/downloads/MuseScore_General_License.md"
   EXPECTED_HASH SHA512=e7065c832eea4c3a8354e9b228d8289ebf48973637eb045ddf3f51cddb46db26423a9a3a984d325d0e3f6d8db4c1f314ef536c5594e17ff636fe7b424447836c
)

# Only run the extract if the samples haven't already been extracted
if(NOT EXISTS "${CMAKE_CURRENT_BINARY_DIR}/generated/samples_wav/1_Temple Block 5-mp.wav")
   execute_process(
      COMMAND sf2extract
         "${CMAKE_CURRENT_BINARY_DIR}/generated/downloads/MuseScore_General.sf2"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/samples_wav"
      COMMAND_ERROR_IS_FATAL ANY
   )
endif()

# Legal text stuff
add_custom_command(
   OUTPUT
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/legal_text.hpp"
   COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/format_legal_text.py"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/font_width.json"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/legal_text.hpp"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/downloads/MuseScore_General_License.md"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/acknowledgements.txt"
   DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/format_legal_text.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/font_mapping.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/font_width.json"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/downloads/MuseScore_General_License.md"
      "${CMAKE_CURRENT_SOURCE_DIR}/assets/acknowledgements.txt"
   VERBATIM
)

add_custom_target(generate_legal_text
   DEPENDS
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/legal_text.hpp"
)

# Text mapping function
add_custom_command(
   OUTPUT
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/font_mapping.hpp"
   COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/create_font_mapping_function.py"
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/font_mapping.hpp"
   DEPENDS
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/create_font_mapping_function.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/common.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/scripts/font_mapping.py"
   VERBATIM
)

add_custom_target(generate_font_mapping
   DEPENDS
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/font_mapping.hpp"
)

# Do main stuff

process_animation(walk obj_pal0/snake obj_pal0/something)

process_paletted_image(font bg_pal0)
process_paletted_image(variable_width_font bg_pal0)
process_paletted_image(test_tileset bg_pal0)
process_palette(obj_pal0)
process_palette(obj_pal1)
process_palette(obj_pal2)
process_palette(obj_pal3)
process_palette(obj_pal4)
process_palette(obj_pal5)
process_palette(obj_pal6)
process_palette(bg_pal0)

process_music(test_song)
process_music(test_song2)
process_music(test_song3)
process_music(title_song)

process_maps(test_map second_map desert desert2 final_map)

process_256_color_bitmap_image(title)
process_256_color_bitmap_image(game_over)
process_256_color_bitmap_image(game_won)

process_screen(file_select)
process_screen(naming_screen)
process_screen(set_skills)
process_screen(learn_skills)

process_sample("424_E's Bassoon E3" 20220 26128 64 test_sound)

set(battle_animations
   attack
   magic_attack
   pink_calamity
   potion
   better_healing
   piercing_cry
   heavy_punch
   blaster
   diamond
   cactus_power
)

foreach(anim ${battle_animations})
   process_battle_animation("${anim}")
endforeach()

add_executable(a_game_about_snakes
   src/main.cpp
   src/map_and_events.cpp
   src/common.cpp
   src/battle.cpp
   src/save_data.cpp
   src/music_engine.cpp
   src/display_stats.cpp
   src/enemy_ai.cpp
   src/font.cpp
)
fix_gba_target(a_game_about_snakes)

target_include_directories(a_game_about_snakes
   PRIVATE
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/"
      "${CMAKE_CURRENT_SOURCE_DIR}/src/")
add_dependencies(a_game_about_snakes
   walk
   obj_pal0 obj_pal1 obj_pal2 obj_pal3 obj_pal4 obj_pal5 obj_pal6
   bg_pal0
   test_tileset
   test_map second_map
   font
   variable_width_font
   generate_font_width
   events
   enemy_graphics
   battle_backgrounds
   battles
   game_over title game_won
   file_select naming_screen set_skills learn_skills
   title_song
   enemy_ai_get_args
   generate_legal_text
   generate_font_mapping
   test_sound
)

foreach(anim ${battle_animations})
   add_dependencies(a_game_about_snakes "battle_anim_${anim}")
endforeach()

target_compile_options(a_game_about_snakes PUBLIC "-nostdlib++")
target_link_options(a_game_about_snakes PUBLIC "-nostdlib++")

add_executable(music_tester gba_tools/music_tester.cpp)
fix_gba_target(music_tester)
target_include_directories(music_tester
   PRIVATE
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/"
      "${CMAKE_CURRENT_SOURCE_DIR}/src/")
add_dependencies(music_tester
   bg_pal0 test_song test_song2 test_song3 font
)
