import QtQuick
import LastMusicPlayer

// How every menu and dialog leaves: a short fade.
Transition {
    enabled: !Motion.reduced

    NumberAnimation { property: "opacity"; to: 0; duration: Motion.popupLeave; easing: Motion.easeOut }
}
