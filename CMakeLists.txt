# Qt6 Widgets "Hello, World!" — two files: this and main.cpp
cmake_minimum_required(VERSION 3.21)

project(vibetool LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

# WIN32 = GUI subsystem on Windows (no console window pops up behind us).
# Same idea as `-mwindows` / `-Wl,--subsystem,windows` in the Win32 project.
qt_add_executable(vibetool WIN32 main.cpp)

target_link_libraries(vibetool PRIVATE Qt6::Widgets)
