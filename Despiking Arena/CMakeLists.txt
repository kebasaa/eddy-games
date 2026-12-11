cmake_minimum_required(VERSION 3.21)

project(DespikingArena VERSION 1.0 LANGUAGES C CXX)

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
    src/tilt.h
    src/kinectaim.cpp
    src/kinectaim.h
    src/kinectguide.cpp
    src/kinectguide.h
    src/kinectsensor.cpp
    src/kinectsensor.h
    src/kinectskeleton.cpp
    src/kinectskeleton.h
    resources.qrc
)

target_link_libraries(DespikingArena PRIVATE Qt6::Widgets)

# sound through miniaudio (third_party/miniaudio, public domain or MIT-0):
# playback and decoding only, the same options for every file
target_include_directories(DespikingArena PRIVATE third_party/miniaudio)
target_compile_definitions(DespikingArena PRIVATE MA_NO_ENCODING MA_NO_FLAC)
set_source_files_properties(src/miniaudio_impl.c PROPERTIES COMPILE_OPTIONS "-w")

# the music and the effects sit beside the exe, as in the portable folder
add_custom_command(TARGET DespikingArena POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:DespikingArena>/assets")

# the Kinect through libfreenect: only its headers are compiled in
# (third_party/libfreenect, Apache 2.0); its DLLs are loaded at run time,
# from beside the exe. Given a libfreenect checkout with a Windows build,
# they are copied there after each build, so the game runs with the Kinect.
target_include_directories(DespikingArena PRIVATE third_party/libfreenect)
set(LIBFREENECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../libfreenect" CACHE PATH
    "a libfreenect checkout with a Windows build, whose DLLs go beside the exe")
set(LIBFREENECT_BUILD_DIRS
    "${LIBFREENECT_ROOT}/build-release/lib/Release"
    "${LIBFREENECT_ROOT}/build-release/bin/Release"
    "${LIBFREENECT_ROOT}/_deps/libusb/build/v145/x64/Release/dll")
find_file(FREENECT_DLL freenect.dll PATHS ${LIBFREENECT_BUILD_DIRS} NO_DEFAULT_PATH)
find_file(FREENECT_NUI_DLL freenect_nui.dll PATHS ${LIBFREENECT_BUILD_DIRS} NO_DEFAULT_PATH)
find_file(LIBUSB_DLL libusb-1.0.dll PATHS ${LIBFREENECT_BUILD_DIRS} NO_DEFAULT_PATH)
if(FREENECT_DLL AND FREENECT_NUI_DLL AND LIBUSB_DLL)
    add_custom_command(TARGET DespikingArena POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${FREENECT_DLL}" "${FREENECT_NUI_DLL}" "${LIBUSB_DLL}" "$<TARGET_FILE_DIR:DespikingArena>")
else()
    message(STATUS "libfreenect's DLLs were not found under ${LIBFREENECT_ROOT}: "
                   "the Kinect works only through the Kinect for Windows Runtime")
endif()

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

    qt_add_executable(tst_tilt tests/tst_tilt.cpp)
    target_include_directories(tst_tilt PRIVATE src)
    target_link_libraries(tst_tilt PRIVATE Qt6::Gui Qt6::Test)
    add_test(NAME tst_tilt COMMAND tst_tilt)
endif()
