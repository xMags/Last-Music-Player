import QtQuick
import LastMusicPlayer

// Said over the downloads while the connection is down.
Rectangle {
    implicitHeight: notice.implicitHeight + 2 * 10
    radius: 10
    color: Theme.accentSel

    Row {
        id: notice

        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.leftMargin: 14
        spacing: 10

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: "wifi-off"
            size: 16
            color: Theme.accentColor
        }

        AppText {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("You're offline. Downloaded songs still play.")
            font: Theme.viewSubtitle
            color: Theme.fgSecondary
        }
    }
}
