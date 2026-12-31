cmake_minimum_required(VERSION 3.20)
project(lc3 LANGUAGES C)

file(GLOB sources "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c")
add_library(lc3 STATIC ${sources})
target_include_directories(lc3 PRIVATE include)
set_target_properties(lc3 PROPERTIES C_STANDARD 11)

install(TARGETS lc3 ARCHIVE DESTINATION lib)
install(FILES include/lc3.h include/lc3_private.h DESTINATION include)
