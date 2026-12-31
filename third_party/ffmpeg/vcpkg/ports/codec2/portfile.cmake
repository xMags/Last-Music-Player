vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO drowe67/codec2
    REF "${VERSION}"
    SHA512 a44e6eb3ec60b81e4dfefaa733c4f8a40c5e2e90454e964b14fbce896edd0877e32d917ce878a619d7e7e544c670231d7d0c9cd35659be6989fd18d474443489
)

# Its own build needs GCC or Clang and brings the radio modems along.
file(COPY "${CMAKE_CURRENT_LIST_DIR}/CMakeLists.txt" DESTINATION "${SOURCE_PATH}")
file(WRITE "${SOURCE_PATH}/include/codec2/version.h" "#define CODEC2_VERSION \"${VERSION}\"\n")

# MSVC has no arrays sized at run time. Each is given the most it can be asked
# for: LPC order 10, 40 values in a rate K vector, 8 frames decoded together,
# 512 points in a transform and 640 samples in an analysis window (16 kHz).
foreach(name IN ITEMS codec2 lpc lsp newamp1 nlp phase quantise)
    set(file "${SOURCE_PATH}/src/${name}.c")
    vcpkg_replace_string("${file}" "[order + 1][order + 1];" "[11][11];" IGNORE_UNCHANGED)
    foreach(size IN ITEMS
            "order=10" "order + 1=11" "(order * 4) + 2=42" "(order / 2) + 1=6"
            "K=40" "K + 2=42" "ndim=40" "Ns=257" "Nfft=512" "n=640" "m_pitch=640"
            "newamp1vq_cb[num].k * newamp1vq_cb[num].m=10240")
        string(REGEX MATCH "^(.*)=([0-9]+)$" matched "${size}")
        foreach(end IN ITEMS ";" ",")
            vcpkg_replace_string("${file}" "[${CMAKE_MATCH_1}]${end}" "[${CMAKE_MATCH_2}]${end}" IGNORE_UNCHANGED)
        endforeach()
    endforeach()
endforeach()
vcpkg_replace_string("${SOURCE_PATH}/src/codec2.c" "COMP HH[M]" "COMP HH[8]")
vcpkg_replace_string("${SOURCE_PATH}/src/codec2.c" "float interpolated_surface_[M]" "float interpolated_surface_[8]")
vcpkg_replace_string("${SOURCE_PATH}/src/newamp1.c" "float aWo_[M];" "float aWo_[8];")
vcpkg_replace_string("${SOURCE_PATH}/src/newamp1.c" "int avoicing_[M], aL_[M], i;" "int avoicing_[8], aL_[8], i;")

vcpkg_cmake_configure(SOURCE_PATH "${SOURCE_PATH}")
vcpkg_cmake_install()
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/COPYING")
