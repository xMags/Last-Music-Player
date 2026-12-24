import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// How a playback addon is: a dot and the word for it. Empty, at the same
// height, while there is nothing to say yet.
RowLayout {
    id: line

    property int status: PlaybackAddonModel.Unknown

    readonly property string words: {
        switch (line.status) {
        case PlaybackAddonModel.Off:
            return qsTr("Off")
        case PlaybackAddonModel.Checking:
            return qsTr("Checking…")
        case PlaybackAddonModel.Ready:
            return qsTr("Ready")
        case PlaybackAddonModel.Unreachable:
            return qsTr("Can't be reached")
        case PlaybackAddonModel.WrongKey:
            return qsTr("Wrong key")
        }
        return ""
    }
    readonly property color ink: {
        switch (line.status) {
        case PlaybackAddonModel.Ready:
            return AddonsStyle.ready
        case PlaybackAddonModel.Unreachable:
        case PlaybackAddonModel.WrongKey:
            return AddonsStyle.danger
        }
        return AddonsStyle.quietText
    }

    implicitHeight: 20
    spacing: 7

    Rectangle {
        implicitWidth: 8
        implicitHeight: 8
        radius: 4
        visible: line.words !== ""
        color: line.ink
    }

    AppText {
        Layout.fillWidth: true
        text: line.words
        font: Theme.chipLabel
        color: line.ink
        horizontalAlignment: Text.AlignLeft
        elide: Text.ElideRight
    }
}
