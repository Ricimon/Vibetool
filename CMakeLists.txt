# vibetool — one app, two configurations:
#   vibetool      : Release build, GUI subsystem   -> vibetool.exe       (no console)
#   vibetool-debug: Debug build,   console subsystem -> vibetool-debug.exe (logs here)
cmake_minimum_required(VERSION 3.21)

project(vibetool LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)   # run moc for Q_OBJECT classes (e.g. ImageConverterPage)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

# Every source file, declared once — both exes are built from the same list.
set(SOURCES
    main.cpp
    qt_utils.cpp
    image_converter/image_converter.cpp)

qt_add_executable(vibetool WIN32 ${SOURCES})      # no console window
qt_add_executable(vibetool-debug ${SOURCES})     # console: qDebug() output goes there

target_link_libraries(vibetool PRIVATE Qt6::Widgets)
target_link_libraries(vibetool-debug PRIVATE Qt6::Widgets)
