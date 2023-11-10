cmake_minimum_required(VERSION 3.20)

project(a_game_about_snakes_proj)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED TRUE)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options($<$<CONFIG:Release>:-s>)
add_link_options($<$<CONFIG:Release>:-flto>)

# We're always going to be GCC based so can just add these
# Disable ABI change warnings because we don't care about them
add_compile_options(-Wall -Wextra -Wpedantic -Wno-psabi)

function(clone_repo name url tag)
   execute_process(COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/repos/${name}")
   execute_process(COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/repo_versions/")
   if (EXISTS "${CMAKE_CURRENT_BINARY_DIR}/repo_versions/${name}")
      file(READ "${CMAKE_CURRENT_BINARY_DIR}/repo_versions/${name}" version)
      if (${version} STREQUAL ${tag})
         return()
      endif()
   endif()
   find_package(Git REQUIRED)
   # gcmd = git command
   function(gcmd)
      execute_process(
         COMMAND ${GIT_EXECUTABLE} ${ARGV}
         WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/repos/${name}"
      )
   endfunction()

   gcmd(init)
   gcmd(remote add origin ${url})
   gcmd(fetch --depth 1 origin ${tag})
   gcmd(checkout FETCH_HEAD)
   # In case of sub-modules
   gcmd(submodule update --init)
   file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/repo_versions/${name}" ${tag})
endfunction()

# We use fmtlib instead of std::format because it produces a smaller binary
clone_repo(fmtlib git@github.com:fmtlib/fmt.git 9.1.0)
# Disable OS support
set(FMT_OS OFF)
add_subdirectory("${CMAKE_CURRENT_BINARY_DIR}/repos/fmtlib")

find_program(ASEPRITE_LOC aseprite PATHS "${CMAKE_CURRENT_SOURCE_DIR}/tools/bin")

if ("${ASEPRITE_LOC}" STREQUAL "ASEPRITE_LOC-NOTFOUND")
   message(FATAL_ERROR "Aseprite does not seem to exist; was prepare_build.sh run?")
endif()

find_program(CREATE_HUFFMAN_TREE_LOC create_huffman_tree PATHS "${CMAKE_CURRENT_SOURCE_DIR}/tools/bin")

if ("${CREATE_HUFFMAN_TREE_LOC}" STREQUAL "CREATE_HUFFMAN_TREE_LOC-NOTFOUND")
   message(FATAL_ERROR "Create Huffman Tree does not seem to exist; was prepare_build.sh run?")
endif()

find_program(FFMPEG_LOCATION ffmpeg REQUIRED)

function(fix_gba_target target)
   add_custom_command(TARGET "${target}" POST_BUILD
      COMMAND "${DEVKITARM_OBJCOPY}" -O binary "$<TARGET_FILE:${target}>" "$<TARGET_FILE:${target}>.gba"
      COMMAND "${DEVKITPRO_GBAFIX}" "$<TARGET_FILE:${target}>.gba" > /dev/null
      # I don't know why but this (which seems like it should be required) breaks the generator
      # BYPRODUCTS "$<TARGET_FILE:${target}>.gba"
      VERBATIM
   )
endfunction()

find_package(Python3 COMPONENTS Interpreter REQUIRED)

# Test to see if cv2 is installed and error if not
execute_process(
   COMMAND "${Python3_EXECUTABLE}" -c "import cv2"
   RESULT_VARIABLE cv2_installed
   OUTPUT_QUIET
   ERROR_QUIET
)

if (NOT ${cv2_installed} EQUAL 0)
   message(FATAL_ERROR "CV2 must be installed for Python3! See https://pypi.org/project/opencv-python/")
endif()

function(process_palette_directory target_name dir_name #[[aesprite files...]])
   # Remove the target name and directory
   list(POP_FRONT ARGV)
   list(POP_FRONT ARGV)
   list(APPEND output_files "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${dir_name}/palette.png")

   # First, process the images using aesprite by extracting them into .png and .json files
   foreach(arg ${ARGV})
      list(APPEND output_files "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${dir_name}/${arg}.json")
      list(APPEND output_files "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${dir_name}/${arg}.png")
      add_custom_command(
         OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${dir_name}/${arg}.json"
         OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${dir_name}/${arg}.png"
         COMMAND "${ASEPRITE_LOC}"
            -b --format json-array --sheet-type vertical
            --data "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${dir_name}/${arg}.json"
            --sheet "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${dir_name}/${arg}.png"
            "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/${dir_name}/${arg}.aseprite"
         DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/${dir_name}/${arg}.aseprite"
         VERBATIM
      )
   endforeach()
   add_custom_command(
      OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${dir_name}/palette.png"
      COMMAND "${CMAKE_COMMAND}"
         -E copy
         "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/${dir_name}/palette.png"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${dir_name}/palette.png"
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/graphics/${dir_name}/palette.png"
      VERBATIM
   )

   # Then, process them into a .hpp file with the Python script
   add_custom_command(
      OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${dir_name}.hpp"
      COMMAND "${Python3_EXECUTABLE}"
         "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_output_image_directory.py"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${dir_name}.hpp"
         "${CMAKE_CURRENT_BINARY_DIR}/generated/graphics/${dir_name}"
         ${ARGV}
      DEPENDS ${output_files}
      DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/scripts/process_output_image_directory.py"
      VERBATIM
   )
   list(APPEND output_files "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/generated/${dir_name}.hpp")

   add_custom_target("${target_name}" DEPENDS ${output_files})
endfunction()

process_palette_directory(obj_pal0 obj_pal0 snake_side snake_back snake_front)

add_executable(a_game_about_snakes src/main.cpp)
fix_gba_target(a_game_about_snakes)

target_link_libraries(a_game_about_snakes fmt::fmt)
target_include_directories(a_game_about_snakes
   PRIVATE
      "${CMAKE_CURRENT_BINARY_DIR}/generated/headers/"
      "${CMAKE_CURRENT_SOURCE_DIR}/src/")
add_dependencies(a_game_about_snakes obj_pal0)
