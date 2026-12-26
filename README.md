<div align="center">
  <img src="assets/logo.png" alt="" width="112" height="112">

  <h1>Last Music Player</h1>

  <p>
    <strong>A fast, good-looking music player for Windows.</strong><br>
    Play the music on your PC, or stream your own collection from a server you run.
  </p>

  <p>
    <a href="../../releases/latest"><img src="assets/download-button.svg" alt="Download for Windows" height="52"></a>
  </p>

  <p>
    <a href="#features">Features</a> ·
    <a href="#three-ways-to-listen">Ways to listen</a> ·
    <a href="#keyboard-shortcuts">Shortcuts</a> ·
    <a href="#build-it-yourself">Build it yourself</a> ·
    <a href="#documentation">Documentation</a>
  </p>
</div>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/home-dark.webp">
    <img src="assets/screenshots/home-light.webp" alt="The home page, with the last song played, playlists and mixes, and the queue beside it" width="100%">
  </picture>
</p>

> [!NOTE]
> The pictures show version 2.0, which isn't released yet. The current download is an early version with an older design. To use 2.0 today, [build it yourself](#build-it-yourself).

## Features

<table>
  <tr>
    <td width="50%"><img src="assets/screenshots/lyrics.webp" alt="The full-screen player, with the lyrics following the song"></td>
    <td width="50%">
      <picture>
        <source media="(prefers-color-scheme: dark)" srcset="assets/screenshots/albums-dark.webp">
        <img src="assets/screenshots/albums-light.webp" alt="The albums in the library, shown as a grid of covers">
      </picture>
    </td>
  </tr>
  <tr>
    <td align="center">Lyrics that follow the song, in a full-screen player</td>
    <td align="center">Your whole library, by album, artist, genre or song</td>
  </tr>
</table>

**Your music**

- Songs, albums, artists, genres, history and most played, from the folder you choose
- MP3 and FLAC from the start; WAV, M4A, AAC, OGG, Opus and WMA can be switched on
- Playlists, liked songs, and mixes made from what you play

**Listening**

- A queue you can reorder, with shuffle, repeat and autoplay
- Lyrics that follow the song, read from your files or looked up online
- Even volume, so you don't reach for the slider between loud and quiet songs
- Picks up where you stopped, even after a restart
- Downloads, casting and control of your other devices, depending on [how you listen](#three-ways-to-listen)

**At home on Windows**

- Media keys, Windows media controls, a choice of output device and a notification-area icon
- Light and dark themes, your own accent color, and Mica or Acrylic backgrounds
- Full keyboard control, screen-reader names, Windows text size and high contrast
- English, Spanish, Hindi, Brazilian Portuguese and Arabic, with a right-to-left layout
- Discord presence, if you want it

## Three ways to listen

You choose one in **Settings**, and can switch at any time.

| | What plays | What you need |
| --- | --- | --- |
| **Offline** | The music in your folder on this PC | Nothing else |
| **API key** | Your own files, plus search, streaming, lyrics and downloads from a server you run | A server that follows the [provider API](docs/PROVIDER_API.md) |
| **Account** | Your own files, plus a library, playlists and likes that stay in sync, streaming, downloads, casting, and control of your other devices | An account, and a build [set up for its service](docs/BUILDING.md#private-configuration) |

This repository holds the Windows app only. It doesn't include a server, music or an account.

## Keyboard shortcuts

<details>
<summary>Show all shortcuts</summary>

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

</details>

## Build it yourself

You need Windows 10 (2004) or later, Visual Studio 2022 with C++, and Qt 6.10.3. In PowerShell 7:

```powershell
git clone https://github.com/xMags/Last-Music-Player.git
cd Last-Music-Player
.\tools\run.ps1
```

This builds the app and starts it. [Building from source](docs/BUILDING.md) has the full setup, including which Qt to use.

## Documentation

- [Building from source](docs/BUILDING.md): setup, tests, translations, packaging and where the code is
- [Provider API](docs/PROVIDER_API.md): what a server has to offer for the app to stream from it

## License

Last Music Player is free software under the [GNU General Public License v3.0](LICENSE). The parts made by others keep their own terms, listed in the [third-party notices](licenses/THIRD-PARTY-NOTICES.txt).

<sub>The songs, artists and covers in the pictures are invented.</sub>
