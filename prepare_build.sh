#!/bin/bash

# Repo tags here for easy updating
NINJA_TAG="v1.11.1"
CMAKE_TAG="v3.28.0-rc4"
ASEPRITE_TAG="v1.3-rc6"

# Move to base repository
cd $(dirname $(realpath "$0"))
base_dir=$(pwd)

# Make tools directory
mkdir -p tools/bin

# Check for ffmpeg
if ! hash ffmpeg; then
   echo "FFMPEG not found; please install it." 2>&1
   exit 1
fi

# Check for git
if ! hash git; then
   echo "Git not found; please install it." 2>&1
   exit 1
fi

# Check for CMake
if ! hash cmake; then
   echo "CMake not found; please install it." 2>&1
   exit 1
fi

# Make sure DEVKITARM is there
if [ "${DEVKITARM}" == "" ] || [ "${DEVKITPRO}" == "" ]; then
   echo "DEVKITARM not found; please install it." 2>&1
   echo "See https://devkitpro.org/wiki/devkitPro_pacman" 2>&1
   exit 1
fi

function clone_repo {
   # $1 == repo name
   # $2 == git tag to clone
   git init
   git remote add origin "$1"
   git fetch --depth 1 origin "$2"
   git checkout FETCH_HEAD
   git submodule update --init
}

# Add the bin directory to the path so ninja can be used
PATH="${base_dir}/toosl/bin:$PATH"

if ! [ -f "./tools/bin/ninja" ]; then
   mkdir -p tools/ninja
   pushd tools/ninja
   clone_repo git@github.com:ninja-build/ninja.git "${NINJA_TAG}"
   cmake -Bbuild -DCMAKE_INSTALL_PREFIX="${base_dir}/tools/" -DCMAKE_BUILD_TYPE=Release
   cmake --build build --target install
   popd
fi

if ! [ -f "./tools/bin/cmake" ]; then
   mkdir -p tools/cmake
   pushd tools/cmake
   clone_repo git@github.com:Kitware/CMake.git "${CMAKE_TAG}"
   cmake -Bbuild -DCMAKE_INSTALL_PREFIX="${base_dir}/tools/" -DCMAKE_BUILD_TYPE=Release -DCMAKE_USE_OPENSSL=OFF -G Ninja
   cmake --build build --target install
   popd
fi

if ! [ -f "./tools/bin/aseprite" ]; then
   mkdir -p tools/aseprite
   pushd tools/aseprite
   clone_repo git@github.com:aseprite/aseprite.git "${ASEPRITE_TAG}"
   cmake -Bbuild -DCMAKE_INSTALL_PREFIX="${base_dir}/tools/" -DCMAKE_BUILD_TYPE=Release -G Ninja
   cmake --build build --target install
   if ! [ "$?" == "0" ]; then
      echo "Could not build Aseprite; dependencies may be missing" 2>&1
      if hash apt; then
         echo "Try installing the following with apt:" 2>&1
         echo "sudo apt install xorg-dev libxcursor-dev libx11-dev" 2>&1
      fi
      exit 1
   fi
   popd
fi

if ! [ -f "./tools/bin/create_huffman_tree" ]; then
   pushd native_code
   cmake -Bbuild -DCMAKE_INSTALL_PREFIX="${base_dir}/tools/" -DCMAKE_BUILD_TYPE=Release -G Ninja
   cmake --build build --target install
   popd
fi

cmake -Bbuild --toolchain ./cmake/devkitarm.cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=True -DCMAKE_BUILD_TYPE=Release -G Ninja
