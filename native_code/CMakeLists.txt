cmake_minimum_required(VERSION 3.20)

project(a_game_about_snakes_native_tools)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED TRUE)
set(CMAKE_CXX_EXTENSIONS OFF)

if (MSVC)
   add_compile_options(/W4)
else()
   add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_executable(create_huffman_tree create_huffman_tree.cpp)

install(TARGETS create_huffman_tree)
