<div align="center">
  <img src="assets/logo.png" alt="Last Music Player logo" width="150" height="150">

  <h1>Last Music Player</h1>

  <p>
    <strong>A fast native Windows music player for the music on your PC, with optional remote playback through your own server or a build-configured account service.</strong>
  </p>

  <p>
    Offline playback comes first. Remote features stay behind either a private build configuration or a small provider contract you control.
  </p>

  <p>
    <img alt="Platform" src="https://img.shields.io/badge/platform-Windows-0078D4?style=for-the-badge&labelColor=20232a">
    <img alt="UI" src="https://img.shields.io/badge/UI-Qt%20Quick-41CD52?style=for-the-badge&labelColor=20232a">
    <img alt="Language" src="https://img.shields.io/badge/language-C%2B%2B20-00599C?style=for-the-badge&labelColor=20232a">
    <img alt="Database" src="https://img.shields.io/badge/data-SQLite-0F766E?style=for-the-badge&labelColor=20232a">
    <img alt="Playback" src="https://img.shields.io/badge/playback-local%20first-16A34A?style=for-the-badge&labelColor=20232a">
  </p>

  <p>
    <a href="../../releases/latest">
      <img alt="Download latest release" src="assets/DownloadLatestRelease.svg">
    </a>
  </p>

  <p>
    <a href="#modes">Modes</a> -
    <a href="#features">Features</a> -
    <a href="#building">Building</a> -
    <a href="#tests">Tests</a> -
    <a href="#source-layout">Source layout</a> -
    <a href="#keyboard-shortcuts">Keyboard shortcuts</a> -
    <a href="#license">License</a>
  </p>
</div>

<p align="center">
  <img src="assets/LastMusicPlayerPreviewClean.png" alt="Last Music Player home screen showing library mixes, the playback queue, and now-playing controls" width="100%">
</p>

> [!NOTE]
> This repository ships the Windows client only. Without account-service build configuration or a server you set up yourself, Last Music Player is a complete music player for the files on your PC; remote features simply stay unavailable.

Version 2.0 is a rewrite of the application on Qt Quick and C++20. It installs over version 1.1 and keeps its settings, library, playlists, downloads and sign-in.

## Modes

The player works in one of three modes, chosen in **Settings**:

| Mode | What it plays | What it needs |
| --- | --- | --- |
| **On this PC** | Music files in the folders you add | Nothing else |
| **Your own server** | Your files, plus search, lyrics, artist and album pages and streaming from a server you run | The server's address and an API key, entered in Settings. The server implements [the provider contract](docs/PROVIDER_API.md). |
| **Account** | Your files, plus a synchronised library, playlists, likes and history, the catalogue, sharing, casting, control of your other devices and downloads | A build with the account service configured (see [Private configuration](#private-configuration)) and a signed-in account |

What each mode can do is decided in one place (`src/core/mode/Capabilities.cpp`), so a feature is either fully there or cleanly absent.

## Features

- Scan and play a music library: songs, albums, artists, genres, history and most played.
- Playlists, liked songs and generated mixes.
- A queue with play next, shuffle, repeat, autoplay and gapless playback; playback resumes where it stopped.
- Time-synced lyrics, a full-screen player and a side panel with the queue and lyrics.
- Downloads for offline listening, with rules for liked and recently played songs, Wi-Fi only and battery.
- Windows media keys and media controls, a choice of output device, and a notification-area icon.
- Optional Discord presence and casting to devices on the network.
- In Account mode, the account's other devices show up next to cast devices: see and control what plays on them, or move playback between them.
- Keyboard navigation throughout, screen-reader names on every control, Windows text size and high-contrast support.
- The library is kept in SQLite on this PC.

## Building

Requirements:

- Windows 10 2004 or later, or Windows 11
- Visual Studio 2022 or later with the **Desktop development with C++** workload and the **C++ CMake tools for Windows** component (CMake and Ninja come with it)
- Qt 6.10.3 with the [qt-fixes](https://github.com/xMags/qt-fixes) patches, which make Qt Quick's text on Windows as clear as the system's own. Build the kit with that repository's script, shared and with Qt WebSockets:

  ```powershell
  scripts\build-qt.ps1 -Shared -Modules qtbase,qtshadertools,qtdeclarative,qtsvg,qtimageformats,qtwebsockets,qttools
  ```

  It installs into `C:\Qt\6.10.3-fixes`. A kit elsewhere, or a stock Qt 6.10.3 for MSVC 2022 64-bit, works with `LMP_QT_ROOT` pointing at it; the build warns that its text will not match release builds

The scripts in `tools/` load the compiler environment themselves, so a plain PowerShell 7 window is enough:

```powershell
.\tools\build.ps1                    # Debug build
.\tools\build.ps1 -Config Release    # Release build
.\tools\run.ps1                      # build and start the Debug app
.\tools\run.ps1 -SmokeTest           # start, load the window, close, report
```

To work in Visual Studio, generate a solution and open it:

```powershell
.\tools\vs.ps1                       # writes LastMusicPlayer.slnx at the repository root and opens it
```

Pick Debug or Release and press F5 to build and start the app. Each project shows its files in their folders. The solution is generated for your PC (git ignores it); its projects and their build files live outside the repository, in `%LOCALAPPDATA%\LastMusicPlayer-build`. It picks up changes to `CMakeLists.txt` files by itself; run the script again after adding or renaming a target, such as a new test, or after switching Qt kits.

The project is a CMake project (`CMakePresets.json`, preset `windows`), so any IDE with CMake support can also open the folder directly.

### Private configuration

Values that are specific to a distributor (the account service's addresses, the Discord application id and a few catalogue settings) are not in the repository. To set them, copy

```text
cmake/private-config.example.cmake
```

to

```text
cmake/private-config.local.cmake
```

(ignored by git), fill in what you need and rebuild with `.\tools\build.ps1 -Reconfigure`. A value left empty keeps the feature that needs it switched off; a build without the file is a complete player for the files on your PC and for your own server. The values are compiled into the program and are not secrets: never put passwords, tokens or keys in this file.

The account service addresses must be origins only (`https://host`, no path). Sign-in uses the system browser with PKCE and a one-time local callback; the session is kept in Windows Credential Manager.

### Translations

The app speaks English, Spanish, Hindi, Arabic and Brazilian Portuguese. English is written in the code, the others are the `.ts` files in `translations/`, which the build turns into resources with the Qt kit's `lrelease` (part of a stock kit, and of the `qttools` module above). After adding or changing a text in the code, collect it into the files, fill in its translations and build. Existing translations are changed in the `.ts` files, with Qt Linguist or a text editor:

```powershell
.\tools\update-translations.ps1                             # lists the texts without a translation
.\tools\update-translations.ps1 -MissingTo new-texts.json   # writes them to a file to fill in
.\tools\update-translations.ps1 -Import new-texts.json      # reads the translations back
```

A text without a translation shows in English; the tests list those, and fail when a translation lost a placeholder such as `%1`.

### Packaging

```powershell
.\tools\package.ps1            # Release build, deployed with its Qt libraries to .build\qt\package
.\tools\Verify-Package.ps1     # checks version, icon, manifest and identity
```

`installer/LastMusicPlayer.iss` turns that folder into a per-user installer with [Inno Setup](https://jrsoftware.org/isinfo.php) (`ISCC.exe installer\LastMusicPlayer.iss`). The installer upgrades version 1.1 in place and removes the files of the old layout.

## Tests

```powershell
.\tools\test.ps1
```

builds Debug, checks every QML file with `qmllint`, and runs all tests through CTest. The tests use generated files and fake network transports; none of them contacts a real service.

## Source layout

```text
src/core/        Portable logic: library, database, playback queue, modes, account, provider,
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
third_party/     Vendored SQLite and TagLib.
licenses/        End-user terms and third-party notices.
```

## Keyboard shortcuts

| Keys | Action |
| --- | --- |
| Space | Play or pause (not while typing in a field) |
| Ctrl+Right / Ctrl+Left | Next / previous song |
| F | Full-screen player on or off |
| Escape | Leave the full-screen player; close a menu or dialog |
| Ctrl+K | Browse, with the cursor in the search field |
| Alt+Left, or the mouse's back button | Back |
| Tab / Shift+Tab | Move between controls |
| Enter or Space | Activate the control that has focus |
| Arrow keys, Home, End | Move in menus |
| Menu key | Open the menu of a card or song |

## License

See [LICENSE](LICENSE).

Third-party components remain under their own terms, listed in
[`THIRD-PARTY-NOTICES.txt`](licenses/THIRD-PARTY-NOTICES.txt).
