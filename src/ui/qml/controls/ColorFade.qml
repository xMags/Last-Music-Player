import QtQuick
import LastMusicPlayer

// Lets a colour answer the pointer softly: `ColorFade on color {}`.
Behavior {
    id: fade

    property int duration: Motion.controlFade

    enabled: !Motion.reduced

    ColorAnimation { duration: fade.duration; easing: Motion.ease }
}
