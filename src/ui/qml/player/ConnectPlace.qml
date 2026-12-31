import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// A place music can play: its icon on a tile, its name over a detail, and room at the end
// for what a row adds.
RowLayout {
    id: place

    required property string iconName
    required property string name
    property string detail: ""
    // Music plays here.
    property bool current: false

    spacing: 12

    Rectangle {
        Layout.preferredWidth: 44
        Layout.preferredHeight: 44
        radius: Theme.radiusMd
        color: place.current ? Theme.accentColor : Theme.mixSrgb(Theme.fg, "transparent", 0.08)

        Icon {
            anchors.centerIn: parent
            name: place.iconName
            size: 20
            color: place.current ? Theme.accentInk : Theme.fg
        }
    }

    Column {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        spacing: 1

        AppText {
            width: parent.width
            text: place.name
            font: Theme.connectRowName
            color: place.current ? Theme.accentColor : Theme.fg
            elide: Text.ElideRight
        }

        AppText {
            width: parent.width
            visible: text !== ""
            text: place.detail
            font: Theme.connectDetail
            color: Theme.fgSecondary
            elide: Text.ElideRight
        }
    }
}
