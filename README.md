<div align="center">
  <img src="assets/logo.png" alt="" width="112" height="112">

  <h1>Last Music Player</h1>

  <p>
    <strong>A fast, good-looking music player for Windows.</strong><br>
    Find music from around the world, listen to live radio, and play the songs on your PC.
  </p>

  <p>
    <a href="../../releases/latest"><img src="assets/download-button.svg" alt="Download for Windows" height="52"></a>
  </p>

  <p>
    <a href="#features">Features</a> ·
    <a href="#where-your-music-comes-from">Where your music comes from</a> ·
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
- MP3, FLAC, WAV, M4A (AAC and ALAC), AAC, OGG, Opus and WMA
- APE, WavPack, DSD, AIFF, TTA, TAK, Musepack, Shorten, AC-3, DTS and every other sound format FFmpeg decodes
- Tracker music (MOD, XM, IT, S3M) and the music of old consoles (NSF, SPC, VGM, GBS)
- The sound of videos, when you turn that on
- Playlists, liked songs, and mixes made from what you play

**Listening**

- A queue you can reorder, with shuffle, repeat and autoplay
- Lyrics that follow the song, read from your files or looked up online
- Podcasts you can follow, that continue where you stopped and play at your speed
- Even volume, so you don't reach for the slider between loud and quiet songs
- Picks up where you stopped, even after a restart
- Downloads, casting and control of your other devices, depending on [where your music comes from](#where-your-music-comes-from)

**At home on Windows**

- Media keys, Windows media controls, a choice of output device and a notification-area icon
- Light and dark themes, your own accent color, and Mica or Acrylic backgrounds
- Full keyboard control, screen-reader names, Windows text size and high contrast
- English, Spanish, Hindi, Brazilian Portuguese and Arabic, with a right-to-left layout
- Discord presence, if you want it

## Where your music comes from

There is nothing to choose first. Search, browse and live radio work as soon as the app is installed, and you can add more at any time.

| | What you get | What you need |
| --- | --- | --- |
| **Built in** | Search and browse music from around the world, and live radio from more than 200 countries | Nothing else |
| **Addons** | What each addon brings, such as playing the songs you find, podcasts or more lyrics | The link of an addon, or [one you write](https://github.com/xMags/Last-Music-Addons) |
| **Account** | A library, playlists and likes that stay in sync, streaming, live radio, podcasts, downloads, casting, and control of your other devices. It takes over from the addons while you're signed in | An account, and a build [set up for its service](docs/BUILDING.md#private-configuration) |
| **Your files** | The songs in your music folder, which always play | A folder with music |

The built-in search finds songs but doesn't play them. For that you need an addon or an account.

To keep to your own files, turn on **Only play music on this PC** in Settings.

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

## License

Last Music Player is free software under the [GNU General Public License v3.0](LICENSE). The parts made by others keep their own terms, listed in the [third-party notices](licenses/THIRD-PARTY-NOTICES.txt). The finished artwork in the released app is not part of this repository and is not covered by this license: all rights reserved.

Last Music Player is an independent project. It is not affiliated with or endorsed by Emby, Jellyfin, Navidrome or Subsonic.

<sub>The songs, artists and covers in the pictures are invented.</sub>
