cmake_minimum_required(VERSION 3.21)

project(FluxRun VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# the version this build is: CI sets it from the release's tag (v1.2.0 is
# 1.2.0); the games started at 1.0.0. A newer release is offered at start.
set(GAME_VERSION "1.0.0" CACHE STRING "The version of this build, as x.y.z")

# the tests are opt-in: cmake -DBUILD_TESTING=ON, then ctest
option(BUILD_TESTING "Build the unit tests" OFF)
include(CTest)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)
qt_standard_project_setup()

qt_add_executable(FluxRun WIN32
    src/main.cpp
    src/fluxrunwindow.cpp
    src/fluxrunwindow.h
    src/fluxrunner.cpp
    src/fluxrunner.h
    src/gameaudio.cpp
    src/gameaudio.h
    src/miniaudio_impl.c
    src/howtobox.cpp
    src/howtobox.h
    src/playerpicker.cpp
    src/playerpicker.h
    src/scorebox.cpp
    src/scorebox.h
    src/scoreboard.cpp
    src/scoreboard.h
    src/gamedata.cpp
    src/gamedata.h
    src/rawdata.cpp
    src/rawdata.h
    src/settingsdialog.cpp
    src/settingsdialog.h
    src/updater.cpp
    src/updater.h
    src/eastereggwidgets.cpp
    src/eastereggwidgets.h
    resources.qrc
)

target_link_libraries(FluxRun PRIVATE Qt6::Widgets Qt6::Network)
target_compile_definitions(FluxRun PRIVATE APP_VERSION="${GAME_VERSION}")

# sound through miniaudio (third_party/miniaudio, public domain or MIT-0):
# playback and decoding only, the same options for every file
target_include_directories(FluxRun PRIVATE third_party/miniaudio)
target_compile_definitions(FluxRun PRIVATE MA_NO_ENCODING MA_NO_FLAC)
set_source_files_properties(src/miniaudio_impl.c PROPERTIES COMPILE_OPTIONS "-w")

# the music and the effects sit beside the exe, as in the portable folder
add_custom_command(TARGET FluxRun POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:FluxRun>/assets")

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(FluxRun PRIVATE -Wall -Wextra)
endif()

if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(tst_updater tests/tst_updater.cpp src/updater.cpp)
    target_include_directories(tst_updater PRIVATE src)
    target_link_libraries(tst_updater PRIVATE Qt6::Widgets Qt6::Network Qt6::Test)
    add_test(NAME tst_updater COMMAND tst_updater)
    set_tests_properties(tst_updater PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    qt_add_executable(tst_scoreboard tests/tst_scoreboard.cpp src/scoreboard.cpp)
    target_include_directories(tst_scoreboard PRIVATE src)
    target_link_libraries(tst_scoreboard PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME tst_scoreboard COMMAND tst_scoreboard)

    qt_add_executable(tst_gameaudio tests/tst_gameaudio.cpp src/gameaudio.cpp src/miniaudio_impl.c)
    target_include_directories(tst_gameaudio PRIVATE src third_party/miniaudio)
    target_compile_definitions(tst_gameaudio PRIVATE MA_NO_ENCODING MA_NO_FLAC
        ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
    target_link_libraries(tst_gameaudio PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME tst_gameaudio COMMAND tst_gameaudio)

    qt_add_executable(tst_rawdata tests/tst_rawdata.cpp src/rawdata.cpp)
    target_include_directories(tst_rawdata PRIVATE src)
    target_link_libraries(tst_rawdata PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME tst_rawdata COMMAND tst_rawdata)
    set_tests_properties(tst_rawdata PROPERTIES TIMEOUT 300)

    qt_add_executable(tst_playerpicker tests/tst_playerpicker.cpp src/playerpicker.cpp src/scoreboard.cpp)
    target_include_directories(tst_playerpicker PRIVATE src)
    target_link_libraries(tst_playerpicker PRIVATE Qt6::Widgets Qt6::Test)
    add_test(NAME tst_playerpicker COMMAND tst_playerpicker)
    set_tests_properties(tst_playerpicker PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")


    # the level tests need the game itself, though no window
    qt_add_executable(tst_levels
        tests/tst_levels.cpp
        src/fluxrunner.cpp
        src/eastereggwidgets.cpp
        src/gameaudio.cpp
        src/howtobox.cpp
        src/playerpicker.cpp
        src/scorebox.cpp
        src/scoreboard.cpp
        src/gamedata.cpp
        src/rawdata.cpp
        src/settingsdialog.cpp
        src/miniaudio_impl.c
        resources.qrc
    )
    target_include_directories(tst_levels PRIVATE src third_party/miniaudio)
    target_compile_definitions(tst_levels PRIVATE MA_NO_ENCODING MA_NO_FLAC)
    target_link_libraries(tst_levels PRIVATE Qt6::Widgets Qt6::Test)
    add_test(NAME tst_levels COMMAND tst_levels)
    set_tests_properties(tst_levels PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 900)
endif()
