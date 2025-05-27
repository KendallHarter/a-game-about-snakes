#!/bin/bash

# Repo tags here for easy updating
NINJA_TAG="v1.11.1"
CMAKE_TAG="v3.28.0-rc4"
ASEPRITE_TAG="v1.3-rc6"
MUSESCORE_TAG="v4.3.2"

# Move to base repository
cd "$(dirname $(realpath "$0"))"
base_dir=$(pwd)

# Make tools directory
mkdir -p tools/bin

if ! hash git 2> /dev/null; then
   echo "Git not found; please install it." 1>&2
   exit 1
fi

if ! hash cmake 2> /dev/null; then
   echo "CMake not found; please install it." 1>&2
   exit 1
fi

if ! hash sox 2> /dev/null; then
   echo "SoX not found; please install it." 1>&2
   exit 1
fi

if ! hash sf2extract 2> /dev/null; then
   echo "sf2extract not found; please install it." 1>&2
   exit 1
fi

# Make sure DEVKITARM is there
if [ "${DEVKITARM}" == "" ] || [ "${DEVKITPRO}" == "" ]; then
   echo "DEVKITARM not found; please install it." 1>&2
   echo "See https://devkitpro.org/wiki/devkitPro_pacman" 1>&2
   exit 1
fi

function clone_repo {
   # $1 == repo name
   # $2 == git tag to clone
   git init
   git remote add origin "$1"
   git fetch --depth 1 origin "$2"
   git checkout FETCH_HEAD
   git submodule update --init --recursive
}

# Add the bin directory to the path so ninja can be used
PATH="${base_dir}/tools/bin:$PATH"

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
   cmake -Bbuild -DCMAKE_INSTALL_PREFIX="${base_dir}/tools/" -DCMAKE_USE_SYSTEM_CURL=TRUE -DCMAKE_BUILD_TYPE=Release -G Ninja
   if [ "$?" != "0" ]; then
      echo 1>&2
      echo "Building CMake failed; this is likely due to lacking OpenSSL libraries and/or Curl" 1>&2
      if hash apt 2> /dev/null; then
         echo "Try installing the following with apt:" 1>&2
         echo "sudo apt install libssl-dev curl" 1>&2
      fi
      exit 1
   fi
   cmake --build build --target install
   # For some reason, running CMake after building it in the same shell breaks
   # So instead, start the script from the beginning
   popd
   "${base_dir}/$(basename "$0")"
   exit $?
fi

if ! [ -f "./tools/bin/aseprite" ]; then
   mkdir -p tools/aseprite
   pushd tools/aseprite
   clone_repo git@github.com:aseprite/aseprite.git "${ASEPRITE_TAG}"
   cmake -Bbuild -DCMAKE_INSTALL_PREFIX="${base_dir}/tools/" -DCMAKE_BUILD_TYPE=Release -G Ninja
   cmake --build build --target install
   if ! [ "$?" == "0" ]; then
      echo 1>&2
      echo "Could not build Aseprite; dependencies may be missing" 1>&2
      if hash apt 2> /dev/null; then
         echo "Try installing the following with apt:" 1>&2
         echo "sudo apt install xorg-dev libxcursor-dev libx11-dev" 1>&2
      fi
      exit 1
   fi
   popd
fi

if ! [ -f "./tools/bin/mscore" ]; then
   mkdir -p tools/musescore
   pushd tools/musescore
   clone_repo https://github.com/musescore/MuseScore.git "${MUSESCORE_TAG}"
   # Set this one to RelWithDebInfo because it doesn't support files made with newer versions
   # but DOES NOT print that information when built in Release mode
   cmake -Bbuild -DCMAKE_INSTALL_PREFIX="${base_dir}/tools/" -DCMAKE_BUILD_TYPE=RelWithDebInfo \
      -DMUE_BUILD_UNIT_TESTS=FALSE -DMUE_BUILD_CRASHPAD_CLIENT=FALSE \
      -G Ninja
   cmake --build build --target install
   if ! [ "$?" == "0" ]; then
      echo 1>&2
      echo "Could not build MuseScore; depedencies may be missing" 1>&2
      if hash apt 2> /dev/null; then
         echo "Try installing the following with apt:" 1>&2
         echo "sudo apt install qtbase5-dev qtchooser qt5-qmake qt5-declarative-devel qtbase5-private-dev qtquickcontrols2-5-dev \\" 1>&2
         echo "     qtbase5-dev-tools qttools5-dev qttools5-dev-tools qtdeclarative5-dev libqt5svg5-dev libsndfile-dev libasound2-dev \\" 1>&2
         echo "     libqt5webenginewidgets5 libqt5networkauth5-dev libqt5xmlpatterns5-dev" 1>&2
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
