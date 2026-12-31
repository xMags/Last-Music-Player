# vcpkg's own port still names the project's former home, which is gone.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO libgme/game-music-emu
    REF "${VERSION}"
    SHA512 3359fe2524773cbb04986893d06f178f820fcc8ba93cec5cb824aebe9bf260c597e130e2ff9c900cf45cc3dc6ce520c812652e3313a6c86a74c6dc5d2b30b3e2
)

# The exact emulator, Nuked, takes seconds to jump within a song.
vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DGME_YM2612_EMU=MAME
        -DGME_BUILD_SHARED=OFF
        -DGME_BUILD_STATIC=ON
        -DGME_BUILD_EXAMPLES=OFF
        -DGME_BUILD_TESTING=OFF
        -DGME_ENABLE_UBSAN=OFF
)
vcpkg_cmake_install()
vcpkg_fixup_pkgconfig()
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/license.txt")
