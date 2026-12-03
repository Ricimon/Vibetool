# vibetool — one app, two configurations:
#   vibetool      : Release build, GUI subsystem   -> vibetool.exe       (no console)
#   vibetool-debug: Debug build,   console subsystem -> vibetool-debug.exe (logs here)
cmake_minimum_required(VERSION 3.21)

project(vibetool LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
# Always export a compile database (build/compile_commands.json): VSCode's
# C/C++ extension reads it for per-file -D defines (WEBP_SUPPORT & co.), so
# its "#if defined(...)" highlighting and intellisense depend on it.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_AUTOMOC ON)   # run moc for Q_OBJECT classes (e.g. ImageConverterPage)
set(CMAKE_AUTORCC ON)   # needed for window/taskbar icon
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(Qt6 REQUIRED COMPONENTS Widgets Multimedia MultimediaWidgets)

# Every source file, declared once — both exes are built from the same list.
set(SOURCES
    src/main.cpp
    src/window.cpp
    src/qt_utils.cpp
    src/image_converter/image_converter.cpp
    src/image_converter/image_decode.cpp
    src/video_tools/video_tools.cpp
    src/icons.qrc)   # Qt resource file: assets embedded into the exe (icon.ico)

# Windows: the .rc is a resource script compiled into each exe (its icon).
# windres from your MinGW handles it; there is nothing to link separately.
if(WIN32)
    list(APPEND SOURCES src/icon.rc)
endif()

qt_add_executable(vibetool WIN32 ${SOURCES})      # no console window
qt_add_executable(vibetool-debug ${SOURCES})     # console: qDebug() output goes there

target_link_libraries(vibetool PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::MultimediaWidgets)
target_link_libraries(vibetool-debug PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::MultimediaWidgets)

# --- Preview decoders: WebP and AVIF, built from source in libs/ (submodules).
# Qt has no reader for these formats, so image_decode.cpp decodes them itself
# (WEBP_SUPPORT / AVIF_SUPPORT are therefore always defined). Everything is
# open source and pinned as a git submodule; nothing from the system distro
# is needed:
#   libs/aom      v3.6.0   aomedia.googlesource.com/aom      — the AV1 codec (aom)
#   libs/libavif  v0.11.1  github.com/AOMediaCodec/libavif   — AVIF decoder, uses aom
#   libs/libwebp  v1.2.4   github.com/webmproject/libwebp    — WebP decoder
# Fetch on a fresh checkout with: git submodule update --init --recursive
# They are static, linked into the exe — no .so/.dll of ours to install, ship,
# or copy next to the binary; only Qt's own libraries stay dynamic. They are
# built by deps/ (its own CMake project + build directory), because aom's
# CMake rewrites its generated headers on every configure: in this project,
# that would rebuild the whole decoder stack on every app re-configure.
# The libs/ project's build directory. Default: libs/build next to the sources.
# Override (-DDEPS_BUILD=...) when this workspace is shared between machines —
# each machine must use its own directory, because the archives in there are
# built by exactly one toolchain at a time.
set(DEPS_BUILD "${CMAKE_CURRENT_SOURCE_DIR}/libs/build" CACHE PATH "decoder libs build directory")
# Static archive names: libX.a on Linux/MinGW, X.lib under MSVC (no prefix).
if(MSVC)
  set(_deps_lib_prefix "")
  set(_deps_lib_ext ".lib")
else()
  set(_deps_lib_prefix "lib")
  set(_deps_lib_ext ".a")
endif()
if(NOT EXISTS ${DEPS_BUILD}/libs/aom/${_deps_lib_prefix}aom${_deps_lib_ext}
   OR NOT EXISTS ${DEPS_BUILD}/libs/libavif/${_deps_lib_prefix}avif${_deps_lib_ext}
   OR NOT EXISTS ${DEPS_BUILD}/libs/libwebp/${_deps_lib_prefix}webp${_deps_lib_ext})
    file(GLOB _deps_found "${DEPS_BUILD}/libs/*/*.lib" "${DEPS_BUILD}/libs/*/*.a")
    message(FATAL_ERROR "Decoder libs not built yet (found: ${_deps_found}). Run the 'build decoder libs' task (libs/ -> libs/build/) first.")
endif()

add_library(aom STATIC IMPORTED)
set_target_properties(aom PROPERTIES IMPORTED_LOCATION ${DEPS_BUILD}/libs/aom/${_deps_lib_prefix}aom${_deps_lib_ext})

add_library(avif STATIC IMPORTED)
set_target_properties(avif PROPERTIES
    IMPORTED_LOCATION ${DEPS_BUILD}/libs/libavif/${_deps_lib_prefix}avif${_deps_lib_ext}
    INTERFACE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/libs/libavif/include)

add_library(webp STATIC IMPORTED)
set_target_properties(webp PROPERTIES
    IMPORTED_LOCATION ${DEPS_BUILD}/libs/libwebp/${_deps_lib_prefix}webp${_deps_lib_ext}
    INTERFACE_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/libs/libwebp/src)

foreach(target vibetool vibetool-debug)
    target_compile_definitions(${target} PRIVATE WEBP_SUPPORT AVIF_SUPPORT)
    target_link_libraries(${target} PRIVATE avif webp aom)   # static: avif needs aom's symbols after it
endforeach()
