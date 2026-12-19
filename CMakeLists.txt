cmake_minimum_required(VERSION 3.25)

project(LastMusicPlayer
    VERSION 2.0.0
    DESCRIPTION "Last Music Player"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Concurrent Gui Network Qml Quick QuickControls2 ShaderTools Svg Test WebSockets)
qt_standard_project_setup(REQUIRES 6.8)

# MSBuild compiles the files of one project one after another unless /MP is
# given; Ninja already runs every compile in parallel.
if(MSVC AND CMAKE_GENERATOR MATCHES "^Visual Studio")
    add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/MP>)
endif()

include(CompilerWarnings)
include(PrivateConfig)

add_subdirectory(third_party/sqlite)
add_subdirectory(third_party/taglib)
add_subdirectory(src/core)
add_subdirectory(src/platform/windows)
add_subdirectory(src/ui)
add_subdirectory(src/app)

# In the Visual Studio solution (tools\vs.ps1), F5 builds and starts the app.
set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT lmp_app)

enable_testing()
add_subdirectory(tests)
