cmake_minimum_required(VERSION 3.21)

project(FluxRun VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# the gesture tests are opt-in: cmake -DBUILD_TESTING=ON, then ctest
option(BUILD_TESTING "Build the Kinect gesture tests" OFF)
include(CTest)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(FluxRun WIN32
    src/main.cpp
    src/fluxrunwindow.cpp
    src/fluxrunwindow.h
    src/fluxrunner.cpp
    src/fluxrunner.h
    src/howtobox.cpp
    src/howtobox.h
    src/eastereggwidgets.cpp
    src/eastereggwidgets.h
    src/kinectbody.cpp
    src/kinectbody.h
    src/kinectsensor.cpp
    src/kinectsensor.h
    src/kinectskeleton.cpp
    src/kinectskeleton.h
    resources.qrc
)

target_link_libraries(FluxRun PRIVATE Qt6::Widgets)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(FluxRun PRIVATE -Wall -Wextra)
endif()

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(tst_kinectbody
        tests/tst_kinectbody.cpp
        src/kinectbody.cpp
        src/kinectskeleton.cpp
    )
    target_include_directories(tst_kinectbody PRIVATE src)
    target_link_libraries(tst_kinectbody PRIVATE Qt6::Gui Qt6::Test)
    add_test(NAME tst_kinectbody COMMAND tst_kinectbody)
endif()
