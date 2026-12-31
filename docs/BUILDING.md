# Building from source

Requirements:

- Windows 10 2004 or later, or Windows 11
- Visual Studio 2022 or later with the **Desktop development with C++** workload and the **C++ CMake tools for Windows** component (CMake and Ninja come with it)
- Qt 6.10.3 with the [qt-fixes](https://github.com/xMags/qt-fixes) patches, which make Qt Quick's text on Windows as clear as the system's own. Build the kit with that repository's script, shared and with Qt WebSockets:

  ```powershell
  scripts\build-qt.ps1 -Shared -Modules qtbase,qtshadertools,qtdeclarative,qtsvg,qtimageformats,qtwebsockets,qttools
  ```

  It installs into `C:\Qt\6.10.3-fixes`. A kit elsewhere, or a stock Qt 6.10.3 for MSVC 2022 64-bit, works with `LMP_QT_ROOT` pointing at it; the build warns that its text will not match release builds
- [MSYS2](https://www.msys2.org/) with `pacman -S make diffutils pkgconf nasm`, and vcpkg (part of the Visual Studio Installer, or `C:\vcpkg`), for the first build only. The app decodes the music files Windows can't play with FFmpeg; `tools\build-ffmpeg.ps1` downloads its source, checks it and builds the sound decoders into `.build\ffmpeg`, which takes a few minutes. The other scripts run it when they are missing. For an MSYS2 or nasm elsewhere than in `C:\msys64`, set `LMP_MSYS_ROOT` and `LMP_NASM`; for another vcpkg, set `LMP_VCPKG` to its `vcpkg.exe`

The scripts in `tools/` load the compiler environment themselves, so a plain PowerShell 7 window is enough:

```powershell
.\tools\build.ps1                    # Debug build
.\tools\build.ps1 -Config Release    # Release build
.\tools\run.ps1                      # build and start the Debug app
.\tools\run.ps1 -SmokeTest           # start, load the window, close, report
```

`run.ps1` keeps one player open at a time: the one that is running stays open while the new one builds, then closes and is replaced.

Debug uses optimized Qt libraries and keeps symbols, assertions and source stepping
in the player. To debug Qt itself with the debug runtime, use a separate build:

```powershell
. .\tools\BuildEnvironment.ps1
Enter-BuildEnvironment
cmake --preset full-debug
cmake --build --preset full-debug --target lmp_app
```

This writes `x64\FullDebug\Last_Music_Player.exe`. The usual Debug build stays in `x64\Debug`.

To work in Visual Studio, generate a solution and open it:

```powershell
.\tools\vs.ps1                       # writes LastMusicPlayer.slnx at the repository root and opens it
```

Pick Debug or Release and press F5 to build and start the app. Each project shows its files in their folders. The solution is generated for your PC (git ignores it); its projects and their build files live outside the repository, in `%LOCALAPPDATA%\LastMusicPlayer-build`. It picks up changes to `CMakeLists.txt` files by itself; run the script again after adding or renaming a target, such as a new test, or after switching Qt kits.

The project is a CMake project (`CMakePresets.json`, preset `windows`), so any IDE with CMake support can also open the folder directly.

## Private configuration

Values that are specific to a distributor (the account service's addresses, the Discord application id and a few catalogue settings) are not in the repository. To set them, copy

```text
cmake/private-config.example.cmake
```

to

```text
cmake/private-config.local.cmake
```

(ignored by git), fill in what you need and rebuild with `.\tools\build.ps1 -Reconfigure`. A value left empty keeps the feature that needs it switched off; a build without the file is a complete player for the files on your PC. The values are compiled into the program and are not secrets: never put passwords, tokens or keys in this file.

The account service addresses must be origins only (`https://host`, no path). Sign-in uses the system browser with PKCE and a one-time local callback; the session is kept in Windows Credential Manager.

## Artwork

The finished pictures for artists, genres, cities, mixes and radio stations are not in the repository. A build without them is complete and shows flat covers in their place. A build that has them reads them from `private/artwork/pictures` (ignored by git), or from the folder in the CMake setting `LMP_ARTWORK_DIR`.

## Translations

English is written in the code; Spanish, Hindi, Arabic and Brazilian Portuguese are the `.ts` files in `translations/`, which the build turns into resources with the Qt kit's `lrelease` (part of a stock kit, and of the `qttools` module above). After adding or changing a text in the code, collect it into the files, fill in its translations and build. Existing translations are changed in the `.ts` files, with Qt Linguist or a text editor:

```powershell
.\tools\update-translations.ps1                             # lists the texts without a translation
.\tools\update-translations.ps1 -MissingTo new-texts.json   # writes them to a file to fill in
.\tools\update-translations.ps1 -Import new-texts.json      # reads the translations back
```

A text without a translation shows in English; the tests list those, and fail when a translation lost a placeholder such as `%1`.

## Packaging

```powershell
.\tools\package.ps1            # Release build, deployed with its Qt libraries to .build\qt\package
.\tools\Verify-Package.ps1     # checks version, icon, manifest and identity
```

`package.ps1` stops when the finished artwork is missing. Add `-WithoutArtwork` to package the flat covers.

`installer/LastMusicPlayer.iss` turns that folder into a per-user installer with [Inno Setup](https://jrsoftware.org/isinfo.php) (`ISCC.exe installer\LastMusicPlayer.iss`). The installer upgrades version 1.1 in place and removes the files of the old layout.

## Tests

```powershell
.\tools\test.ps1
```

builds Debug, checks every QML file with `qmllint`, and runs all tests through CTest. The tests use generated files and fake network transports; none of them contacts a real service. The short sound files in `tests/data/sound` are made by the `make_samples.py` beside them.

## Source layout

```text
src/core/        Portable logic: library, database, playback queue, modes, account,
                 downloads, casting, presence. No user interface and no Windows calls.
src/platform/    Small interfaces to the operating system, with the Windows implementations in
                 src/platform/windows/ (audio, media controls, tray, credentials, DNS-SD).
src/ui/          View models for each screen (C++) and the QML in src/ui/qml/.
src/app/         Start-up: builds every service and connects them (CompositionRoot).
translations/    The app's texts in each language.
tests/           Tests for core, platform and ui, with shared fakes.
tools/           Build, run, test, package and check scripts.
installer/       Inno Setup script.
assets/          Icons, images and bundled fonts.
third_party/     Vendored SQLite and TagLib, and how FFmpeg is linked.
licenses/        End-user terms and third-party notices.
```

What each way of listening can do is decided in one place, `src/core/mode/Capabilities.cpp`, so a feature is either fully there or cleanly absent. The library is kept in SQLite on the PC.
