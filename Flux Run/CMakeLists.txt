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
# (in a macOS app bundle, in its Resources)
if(APPLE)
    set(ASSETS_DESTINATION "$<TARGET_BUNDLE_CONTENT_DIR:FluxRun>/Resources/assets")
else()
    set(ASSETS_DESTINATION "$<TARGET_FILE_DIR:FluxRun>/assets")
endif()
add_custom_command(TARGET FluxRun POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets" "${ASSETS_DESTINATION}")

# the icon, on the exe on Windows: compiled on its own, as windres is handed
# the game's include folders unquoted, and a space in one breaks it
if(WIN32)
    add_library(FluxRunIcon OBJECT packaging/fluxrun.rc)
    set_target_properties(FluxRunIcon PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    target_link_libraries(FluxRun PRIVATE FluxRunIcon)
endif()

# installing and packaging: a macOS app bundle, and on Linux the usual
# places under the prefix, packed into a .deb or an .rpm by CPack. The
# game finds its sounds in ../Resources/assets or ../share/fluxrun/assets.
if(APPLE)
    set_target_properties(FluxRun PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "Flux Run"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.kebasaa.fluxrun"
        MACOSX_BUNDLE_BUNDLE_VERSION "${GAME_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${GAME_VERSION}"
        MACOSX_BUNDLE_ICON_FILE fluxrun.icns)
    set_source_files_properties(packaging/fluxrun.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(FluxRun PRIVATE packaging/fluxrun.icns)
    install(TARGETS FluxRun BUNDLE DESTINATION .)
elseif(UNIX)
    include(GNUInstallDirs)
    set_target_properties(FluxRun PROPERTIES OUTPUT_NAME fluxrun)
    install(TARGETS FluxRun RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(DIRECTORY assets/ DESTINATION ${CMAKE_INSTALL_DATADIR}/fluxrun/assets)
    install(FILES packaging/fluxrun.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/fluxrun.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/fluxrun)
    install(FILES third_party/miniaudio/LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/fluxrun
            RENAME miniaudio-LICENSE)

    set(CPACK_PACKAGE_NAME fluxrun)
    # a pre-release (1.1.0-rc1) as packages want it: 1.1.0~rc1, before 1.1.0
    string(REPLACE "-" "~" PACKAGE_VERSION "${GAME_VERSION}")
    set(CPACK_PACKAGE_VERSION "${PACKAGE_VERSION}")
    set(CPACK_PACKAGE_VENDOR "kebasaa")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Flux Run: a run across a week of eddy covariance data at the Swiss FluxNet sites")
    set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/kebasaa/eddy-games")
    set(CPACK_PACKAGE_CONTACT "kebasaa <https://github.com/kebasaa/eddy-games>")
    set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_SECTION games)
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
    set(CPACK_RPM_PACKAGE_LICENSE "GPL-3.0-or-later")
    set(CPACK_RPM_PACKAGE_GROUP "Amusements/Games")
    # folders the system already owns
    set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
        /usr/share/applications /usr/share/icons /usr/share/icons/hicolor
        /usr/share/icons/hicolor/256x256 /usr/share/icons/hicolor/256x256/apps /usr/share/doc)
    include(CPack)
endif()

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
