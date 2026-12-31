import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// The "..." of a Library song row, there while the row is pointed at.
IconButton {
    id: more

    required property SongButton song

    opacity: song.hovered || more.activeFocus ? 1 : 0
    iconName: "more"
    shape: IconButton.Square
    iconSize: 14
    Accessible.name: qsTr("More options for %1").arg(song.title)
    ToolTip.visible: more.hovered
    ToolTip.text: qsTr("More")
    ToolTip.delay: 500

    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.controlFade; easing: Motion.ease }
    }

    onClicked: more.song.menuRequested(more.mapToItem(more.song, more.width / 2, more.height), false)
}
