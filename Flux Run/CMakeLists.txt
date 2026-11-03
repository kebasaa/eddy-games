cmake_minimum_required(VERSION 3.21)

project(FluxRun VERSION 1.0 LANGUAGES C CXX)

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
    src/gameaudio.cpp
    src/gameaudio.h
    src/miniaudio_impl.c
    src/howtobox.cpp
    src/howtobox.h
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
    qt_add_executable(tst_kinectbody
        tests/tst_kinectbody.cpp
        src/kinectbody.cpp
        src/kinectskeleton.cpp
    )
    target_include_directories(tst_kinectbody PRIVATE src)
    target_link_libraries(tst_kinectbody PRIVATE Qt6::Gui Qt6::Test)
    add_test(NAME tst_kinectbody COMMAND tst_kinectbody)

    qt_add_executable(tst_scoreboard tests/tst_scoreboard.cpp src/scoreboard.cpp)
    target_include_directories(tst_scoreboard PRIVATE src)
    target_link_libraries(tst_scoreboard PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME tst_scoreboard COMMAND tst_scoreboard)

    qt_add_executable(tst_rawdata tests/tst_rawdata.cpp src/rawdata.cpp)
    target_include_directories(tst_rawdata PRIVATE src)
    target_link_libraries(tst_rawdata PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME tst_rawdata COMMAND tst_rawdata)
    set_tests_properties(tst_rawdata PROPERTIES TIMEOUT 300)

    # the level tests need the game itself, though no window
    qt_add_executable(tst_levels
        tests/tst_levels.cpp
        src/fluxrunner.cpp
        src/eastereggwidgets.cpp
        src/gameaudio.cpp
        src/howtobox.cpp
        src/scorebox.cpp
        src/scoreboard.cpp
        src/gamedata.cpp
        src/rawdata.cpp
        src/settingsdialog.cpp
        src/kinectbody.cpp
        src/kinectsensor.cpp
        src/kinectskeleton.cpp
        src/miniaudio_impl.c
        resources.qrc
    )
    target_include_directories(tst_levels PRIVATE src third_party/miniaudio)
    target_compile_definitions(tst_levels PRIVATE MA_NO_ENCODING MA_NO_FLAC)
    target_link_libraries(tst_levels PRIVATE Qt6::Widgets Qt6::Test)
    add_test(NAME tst_levels COMMAND tst_levels)
    set_tests_properties(tst_levels PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 900)
endif()
