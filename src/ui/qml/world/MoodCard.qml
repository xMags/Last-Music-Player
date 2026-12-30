pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A mood: its name on a moving scene, taller than it is wide.
PictureCard {
    id: card

    required property int index
    required property string tileObject
    required property color tileColor
    // On show; the scene rests while it is not.
    property bool moving: true

    height: Math.round(width * 4 / 3)
    picture: MoodScene {
        mood: card.tileObject
        tint: card.tileColor
        moving: card.moving
    }
    titleSize: 21
    // The scenes are dark at the foot already.
    shaded: false
    Accessible.name: qsTr("Browse %1").arg(card.title)
}
