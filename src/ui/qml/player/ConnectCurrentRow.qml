import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// Where the music plays now: the device in the accent, the song, and moving bars, or Stop
// while a TV or speaker plays it.
Item {
    id: row

    readonly property var place: App.cast.current
    readonly property bool isCasting: place.kind === "cast"

    implicitHeight: 60

    ConnectPlace {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        current: true
        iconName: row.place.icon ?? "desktop"
        name: row.place.name ?? ""
        detail: [App.playerBar.displayTitle, row.place.detail].filter(part => part).join(" · ")

        EqBars {
            Layout.alignment: Qt.AlignVCenter
            visible: running
            running: !row.isCasting && App.playerBar.playing
        }

        T.Button {
            id: stop

            visible: row.isCasting
            implicitWidth: stopLabel.implicitWidth + 2 * 14
            implicitHeight: 32
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            Accessible.name: stopLabel.text
            onClicked: App.cast.choose("stop")

            HoverHandler { cursorShape: Qt.PointingHandCursor }

            contentItem: AppText {
                id: stopLabel

                text: qsTr("Stop")
                font: Theme.connectStop
                color: Theme.fg
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }

            background: ButtonSurface {
                radius: height / 2
                color: Theme.mixSrgb(Theme.fg, "transparent", stop.hovered ? 0.14 : 0.08)
                focusShown: stop.visualFocus
            }
        }
    }
}
