# The sound decoders of FFmpeg, built by tools/build-ffmpeg.ps1 into
# .build/ffmpeg (tools/build.ps1 runs it the first time). They read the music
# files Windows has no decoder for. Linked statically, under the LGPL 2.1 or later.
set(LMP_FFMPEG_VERSION "9.0.2")
set(LMP_FFMPEG_ROOT "${CMAKE_SOURCE_DIR}/.build/ffmpeg/${LMP_FFMPEG_VERSION}" CACHE PATH
    "Where tools/build-ffmpeg.ps1 put FFmpeg's libraries")

if(NOT EXISTS "${LMP_FFMPEG_ROOT}/lib/avcodec.lib")
    message(FATAL_ERROR
        "FFmpeg's libraries are missing from '${LMP_FFMPEG_ROOT}'. "
        "Build them with tools\\build-ffmpeg.ps1, as docs/BUILDING.md describes.")
endif()

add_library(lmp_ffmpeg INTERFACE)
target_include_directories(lmp_ffmpeg SYSTEM INTERFACE "${LMP_FFMPEG_ROOT}/include")
target_link_libraries(lmp_ffmpeg INTERFACE
    "${LMP_FFMPEG_ROOT}/lib/avformat.lib"
    "${LMP_FFMPEG_ROOT}/lib/avcodec.lib"
    "${LMP_FFMPEG_ROOT}/lib/swresample.lib"
    "${LMP_FFMPEG_ROOT}/lib/avutil.lib"
    bcrypt ole32 user32)
