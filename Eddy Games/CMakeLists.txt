cmake_minimum_required(VERSION 3.21)

project(EddyGames VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# the tests are opt-in: cmake -DBUILD_TESTING=ON, then ctest
option(BUILD_TESTING "Build the unit tests" OFF)
include(CTest)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

qt_add_executable(EddyGames WIN32
    src/main.cpp
    src/menuwindow.cpp
    src/menuwindow.h
    src/gamecard.cpp
    src/gamecard.h
    src/gamelauncher.cpp
    src/gamelauncher.h
    resources.qrc
)

target_link_libraries(EddyGames PRIVATE Qt6::Widgets)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(EddyGames PRIVATE -Wall -Wextra)
endif()

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    # stands in for the two games, in the folders the menu looks for them
    foreach(game FluxRun DespikingArena)
        qt_add_executable(fake_${game} tests/fakegame.cpp)
        target_link_libraries(fake_${game} PRIVATE Qt6::Core)
        set_target_properties(fake_${game} PROPERTIES
            OUTPUT_NAME ${game}
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/tests/${game}")
    endforeach()

    qt_add_executable(tst_menu
        tests/tst_menu.cpp
        src/menuwindow.cpp
        src/gamecard.cpp
        src/gamelauncher.cpp
        resources.qrc
    )
    set_target_properties(tst_menu PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/tests")
    target_include_directories(tst_menu PRIVATE src)
    target_link_libraries(tst_menu PRIVATE Qt6::Widgets Qt6::Test)
    add_dependencies(tst_menu fake_FluxRun fake_DespikingArena)
    add_test(NAME tst_menu COMMAND tst_menu)
    set_tests_properties(tst_menu PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
