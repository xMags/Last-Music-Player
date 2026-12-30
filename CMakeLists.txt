cmake_minimum_required(VERSION 3.25)

project(LastMusicPlayer
    VERSION 2.0.0
    DESCRIPTION "Last Music Player"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Keep the player's Debug symbols, assertions and source stepping. Qt and
# every library crossing its C++ boundary must use the same MSVC runtime.
option(LMP_FULL_DEBUG "Use the debug Qt libraries and debug runtime in Debug" OFF)
if(MSVC AND NOT LMP_FULL_DEBUG)
    set(CMAKE_MAP_IMPORTED_CONFIG_DEBUG "Release;RelWithDebInfo;")
    set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreadedDLL)
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Concurrent Gui Network Qml Quick QuickControls2 ShaderTools Svg Test WebSockets)
qt_standard_project_setup(REQUIRES 6.8)

# Turns translations/*.ts into what the app reads. Part of a stock Qt; a kit
# built from source needs the qttools module.
find_package(Qt6LinguistTools QUIET)
if(NOT Qt6LinguistTools_FOUND)
    message(FATAL_ERROR
        "The Qt kit has no Linguist tools (lrelease), which the app's texts need. "
        "Build the kit with the qttools module, as docs/BUILDING.md describes, or use a stock Qt 6.10.3 kit.")
endif()

# MSBuild compiles the files of one project one after another unless /MP is
# given; Ninja already runs every compile in parallel.
if(MSVC AND CMAKE_GENERATOR MATCHES "^Visual Studio")
    add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/MP>)
endif()

include(CompilerWarnings)
include(PrivateConfig)
include(SourceGroups)

add_subdirectory(third_party/sqlite)
add_subdirectory(third_party/taglib)
add_subdirectory(third_party/ffmpeg)
add_subdirectory(src/core)
add_subdirectory(src/platform/windows)
add_subdirectory(src/ui)
add_subdirectory(src/app)

# In the Visual Studio solution (tools\vs.ps1), F5 builds and starts the app.
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT lmp_app)

# Puts the helper targets Qt generates for the QML module under Qt's own
# folder in the solution, leaving the app and its libraries at the top. Some
# of them are created only when Qt finalizes the project, hence the deferral.
function(lmp_group_qt_helper_targets)
    foreach(dir IN ITEMS "${CMAKE_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}/src/ui")
        get_property(targets DIRECTORY "${dir}" PROPERTY BUILDSYSTEM_TARGETS)
        foreach(target IN LISTS targets)
            if(target MATCHES "^(all_aotstats|generate_qmlls_build_ini_file|lmp_ui_resources_[0-9]+|lmp_uiplugin_init)$")
                set_property(TARGET ${target} PROPERTY FOLDER "QtInternalTargets")
            endif()
        endforeach()
    endforeach()
endfunction()
cmake_language(DEFER CALL lmp_group_qt_helper_targets)

enable_testing()
add_subdirectory(tests)
