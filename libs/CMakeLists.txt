# The decoder stack: WebP + AVIF, built from the submodules in this directory.
#
# This is a separate CMake project with its own build directory (libs/build).
# Why: aom's CMake re-runs its constant-table generation on every configure,
# so if it were part of the app project (../CMakeLists.txt), every app
# re-configure would mark the whole decoder stack stale and force a
# minutes-long rebuild of it. Built once here; the app project just links
# the resulting static libs.
cmake_minimum_required(VERSION 3.21)

project(libs LANGUAGES C CXX)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)    # static everything below
# aom: plain-C build — no assembler (nasm/yasm) needed, so no extra toolchain.
# generic x86-64 code is plenty for decoding preview-sized frames.
set(AOM_TARGET_CPU "generic" CACHE STRING "" FORCE)
set(ENABLE_TESTS 0 CACHE BOOL "" FORCE)           # aom: no gtest/examples/tools
set(ENABLE_EXAMPLES 0 CACHE BOOL "" FORCE)
set(ENABLE_TOOLS 0 CACHE BOOL "" FORCE)

# aom's build system force-rewrites the global CMAKE_*_FLAGS variables; save
# and restore them so it can't leak out of here.
set(_keep_CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
set(_keep_CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")

add_subdirectory(aom ${CMAKE_BINARY_DIR}/libs/aom)   # target `aom`
set(CMAKE_C_FLAGS "${_keep_CMAKE_C_FLAGS}" CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS "${_keep_CMAKE_CXX_FLAGS}" CACHE STRING "" FORCE)

set(AOM_LIBRARIES aom)          # libavif links that target (no find_package)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/aom)   # <aom/...> for libavif's glue

set(AVIF_CODEC_AOM ON CACHE BOOL "" FORCE)         # decode AV1 through aom
set(AVIF_ENABLE_WERROR OFF CACHE BOOL "" FORCE)    # don't fail on fresh-machine compiler warnings
add_subdirectory(libavif ${CMAKE_BINARY_DIR}/libs/libavif)  # target `avif`
add_subdirectory(libwebp ${CMAKE_BINARY_DIR}/libs/libwebp)  # target `webp`
