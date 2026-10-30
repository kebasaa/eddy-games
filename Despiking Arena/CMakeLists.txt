cmake_minimum_required(VERSION 3.21)

project(DespikingArena VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(DespikingArena WIN32
    src/main.cpp
    src/despikingarenawindow.cpp
    src/despikingarenawindow.h
    src/despikearena.cpp
    src/despikearena.h
    src/eastereggwidgets.cpp
    src/eastereggwidgets.h
    resources.qrc
)

target_link_libraries(DespikingArena PRIVATE Qt6::Widgets)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(DespikingArena PRIVATE -Wall -Wextra)
endif()
