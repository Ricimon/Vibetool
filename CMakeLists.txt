# vibetool — one app, two configurations:
#   vibetool      : Release build, GUI subsystem   -> vibetool.exe       (no console)
#   vibetool-debug: Debug build,   console subsystem -> vibetool-debug.exe (logs here)
cmake_minimum_required(VERSION 3.21)

project(vibetool LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

qt_add_executable(vibetool WIN32 main.cpp qt_utils.cpp image_converter/image_converter.cpp)      # no console window
qt_add_executable(vibetool-debug main.cpp qt_utils.cpp image_converter/image_converter.cpp)     # console: qDebug() output goes there

target_link_libraries(vibetool PRIVATE Qt6::Widgets)
target_link_libraries(vibetool-debug PRIVATE Qt6::Widgets)
