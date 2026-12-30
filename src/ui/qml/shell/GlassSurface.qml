import QtQuick
import LastMusicPlayer

// A part of the window frame around the content panel (the sidebar, the
// player bar): see-through while the system backdrop shows, the frame colour
// otherwise.
Rectangle {
    color: App.windowChrome.backdropActive ? "transparent" : Theme.frame
}
