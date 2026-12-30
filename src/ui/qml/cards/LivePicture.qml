import QtQuick
import LastMusicPlayer

// A picture the graphics card paints live, with round corners. All of them move by one
// clock (SilkClock), each while `moving` and shown.
ShaderEffect {
    id: live

    property real radius: Theme.radius2xl
    // False while its owner is out of view.
    property bool moving: true
    readonly property bool counted: live.moving && live.visible

    onCountedChanged: SilkClock.moving += live.counted ? 1 : -1
    Component.onDestruction: {
        if (live.counted)
            SilkClock.moving -= 1
    }

    // Read by the shader, by name.
    readonly property real seconds: SilkClock.seconds
    readonly property size itemSize: Qt.size(width, height)
    readonly property real cornerRadius: live.radius
}
