# vibetool — one app, two configurations:
#   vibetool      : Release build, GUI subsystem   -> vibetool.exe       (no console)
#   vibetool-debug: Debug build,   console subsystem -> vibetool-debug.exe (logs here)
cmake_minimum_required(VERSION 3.21)

project(vibetool LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)   # run moc for Q_OBJECT classes (e.g. ImageConverterPage)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

# Every source file, declared once — both exes are built from the same list.
set(SOURCES
    main.cpp
    qt_utils.cpp
    image_converter/image_converter.cpp
    image_converter/image_decode.cpp)

qt_add_executable(vibetool WIN32 ${SOURCES})      # no console window
qt_add_executable(vibetool-debug ${SOURCES})     # console: qDebug() output goes there

target_link_libraries(vibetool PRIVATE Qt6::Widgets)
target_link_libraries(vibetool-debug PRIVATE Qt6::Widgets)

# --- Preview decoders: WebP and AVIF, built from source in libs/ (submodules).
# Qt has no reader for these formats, so image_decode.cpp decodes them itself
# (WEBP_SUPPORT / AVIF_SUPPORT are therefore always defined). Everything is
# open source and pinned as a git submodule; nothing from the system distro
# is needed:
#   libs/aom      v3.6.0   aomedia.googlesource.com/aom      — the AV1 codec (aom)
#   libs/libavif  v0.11.1  github.com/AOMediaCodec/libavif   — AVIF decoder, uses aom
#   libs/libwebp  v1.2.4   github.com/webmproject/libwebp    — WebP decoder
# Fetch on a fresh checkout with: git submodule update --init --recursive
# They build static and are linked into the exe: no .so/.dll of ours to
# install, ship, or copy next to the binary — only Qt's own libraries stay
# dynamic. aom's build generates its constant tables, so Perl is required
# (Linux: perl-base; Windows: any, e.g. winget install ActiveState.Perl).

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)    # static everything above
# aom: plain-C build — no assembler (nasm/yasm) needed, so no extra toolchain.
# generic x86-64 code is plenty for decoding preview-sized frames.
set(AOM_TARGET_CPU "generic" CACHE STRING "" FORCE)
set(ENABLE_TESTS 0 CACHE BOOL "" FORCE)           # aom: no gtest/examples/tools
set(ENABLE_EXAMPLES 0 CACHE BOOL "" FORCE)
set(ENABLE_TOOLS 0 CACHE BOOL "" FORCE)

# aom's build system force-rewrites the global CMAKE_*_FLAGS variables; save
# and restore them so it can't leak into our targets.
set(_keep_CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
set(_keep_CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")

add_subdirectory(libs/aom)      # target `aom`
set(CMAKE_C_FLAGS "${_keep_CMAKE_C_FLAGS}" CACHE STRING "" FORCE)
set(CMAKE_CXX_FLAGS "${_keep_CMAKE_CXX_FLAGS}" CACHE STRING "" FORCE)

set(AOM_LIBRARIES aom)          # libavif links that target (no find_package)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/libs/aom)   # <aom/...> for libavif's glue

set(AVIF_CODEC_AOM ON CACHE BOOL "" FORCE)         # decode AV1 through aom
set(AVIF_ENABLE_WERROR OFF CACHE BOOL "" FORCE)    # don't fail on fresh-machine compiler warnings
add_subdirectory(libs/libavif)  # target `avif`
add_subdirectory(libs/libwebp)  # target `webp`

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/libs/libavif/include
                    ${CMAKE_CURRENT_SOURCE_DIR}/libs/libwebp/src)

foreach(target vibetool vibetool-debug)
    target_compile_definitions(${target} PRIVATE WEBP_SUPPORT AVIF_SUPPORT)
    target_link_libraries(${target} PRIVATE avif webp)   # aom propagates via avif
endforeach()
