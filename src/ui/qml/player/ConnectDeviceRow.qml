import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A device or receiver in the Connect panel; a click moves the music there.
T.AbstractButton {
    id: row

    // {id, icon, name, detail}
    required property var device

    implicitHeight: 60
    leftPadding: 8
    rightPadding: 8
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: row.device.name
    Accessible.description: row.device.detail
    onClicked: App.cast.choose(row.device.id)

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    contentItem: ConnectPlace {
        iconName: row.device.icon
        name: row.device.name
        detail: row.device.detail
    }

    background: ButtonSurface {
        radius: Theme.radiusMd
        color: row.hovered ? Theme.hover : Qt.alpha(Theme.hover, 0)
        focusShown: row.visualFocus
        focusOffset: -2
    }
}
