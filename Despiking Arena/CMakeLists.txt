cmake_minimum_required(VERSION 3.21)

project(DespikingArena VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# the gesture tests are opt-in: cmake -DBUILD_TESTING=ON, then ctest
option(BUILD_TESTING "Build the Kinect gesture tests" OFF)
include(CTest)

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
    src/howtobox.cpp
    src/howtobox.h
    src/kinectaim.cpp
    src/kinectaim.h
    src/kinectsensor.cpp
    src/kinectsensor.h
    src/kinectskeleton.cpp
    src/kinectskeleton.h
    resources.qrc
)

target_link_libraries(DespikingArena PRIVATE Qt6::Widgets)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(DespikingArena PRIVATE -Wall -Wextra)
endif()

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(tst_kinectaim
        tests/tst_kinectaim.cpp
        src/kinectaim.cpp
        src/kinectskeleton.cpp
    )
    target_include_directories(tst_kinectaim PRIVATE src)
    target_link_libraries(tst_kinectaim PRIVATE Qt6::Gui Qt6::Test)
    add_test(NAME tst_kinectaim COMMAND tst_kinectaim)
endif()
