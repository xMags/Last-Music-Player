# The sound decoders of FFmpeg, with the libraries they use, made by
# tools/build-ffmpeg.ps1 into .build/ffmpeg (tools/build.ps1 runs it the first
# time). They read the music files Windows has no decoder for. Linked statically,
# under the GPL 3, as the app is.
set(LMP_FFMPEG_VERSION "9.1")
# Where tools/build-ffmpeg.ps1 put them. Not kept in the cache, which would
# hold on to the folder of an older version.
if(NOT LMP_FFMPEG_ROOT)
    set(LMP_FFMPEG_ROOT "${CMAKE_SOURCE_DIR}/.build/ffmpeg/${LMP_FFMPEG_VERSION}")
endif()

if(NOT EXISTS "${LMP_FFMPEG_ROOT}/COPYING.GPLv3")
    message(FATAL_ERROR
        "FFmpeg's libraries are missing from '${LMP_FFMPEG_ROOT}'. "
        "Build them with tools\\build-ffmpeg.ps1, as docs/BUILDING.md describes.")
endif()

# libopenmpt and libgme are C++, so they have to use the runtime the app does.
if(LMP_FULL_DEBUG)
    set(music_libraries "${LMP_FFMPEG_ROOT}/music/debug/lib")
    set(zlib_name zsd)
else()
    set(music_libraries "${LMP_FFMPEG_ROOT}/music/lib")
    set(zlib_name zs)
endif()

add_library(lmp_ffmpeg INTERFACE)
target_include_directories(lmp_ffmpeg SYSTEM INTERFACE "${LMP_FFMPEG_ROOT}/include")
target_link_libraries(lmp_ffmpeg INTERFACE
    "${LMP_FFMPEG_ROOT}/lib/avformat.lib"
    "${LMP_FFMPEG_ROOT}/lib/avcodec.lib"
    "${LMP_FFMPEG_ROOT}/lib/swresample.lib"
    "${LMP_FFMPEG_ROOT}/lib/avutil.lib"
    "${music_libraries}/openmpt.lib"
    "${music_libraries}/gme.lib"
    "${music_libraries}/lc3.lib"
    "${music_libraries}/codec2.lib"
    "${music_libraries}/mpg123.lib"
    "${music_libraries}/vorbisfile.lib"
    "${music_libraries}/vorbis.lib"
    "${music_libraries}/ogg.lib"
    "${music_libraries}/${zlib_name}.lib"
    bcrypt ole32 rpcrt4 shlwapi user32)
