pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// The foot of the welcome flow: Back, the faces picked so far, what is still missing and the
// button on.
Rectangle {
    id: foot

    required property real columnWidth
    readonly property bool picksArtists: App.welcome.step === "artists"

    implicitHeight: 80
    color: Theme.canvas

    Rectangle {
        width: parent.width
        height: 1
        color: Theme.divider
    }

    RowLayout {
        anchors.centerIn: parent
        width: foot.columnWidth
        spacing: 16

        T.AbstractButton {
            id: back

            visible: foot.picksArtists
            implicitWidth: 40
            implicitHeight: 40
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            Accessible.name: qsTr("Back to languages")
            onClicked: App.welcome.back()

            HoverHandler { cursorShape: Qt.PointingHandCursor }

            contentItem: Item {
                Icon {
                    anchors.centerIn: parent
                    name: "chevron"
                    size: 18
                    rotation: 180
                    color: Theme.fg
                }
            }

            background: ButtonSurface {
                radius: height / 2
                color: Theme.mixSrgb(Theme.fg, "transparent", back.hovered ? 0.12 : 0.07)
                focusShown: back.visualFocus
            }
        }

        // The newest faces, "+N" for older ones and rings for those still to pick.
        Row {
            visible: foot.picksArtists
            spacing: -8

            Place {
                visible: App.welcome.trayMore > 0
                color: Theme.neutral

                AppText {
                    anchors.centerIn: parent
                    text: "+" + App.welcome.trayMore
                    font: Theme.welcomeTrayMore
                    color: Theme.fgSecondary
                }
            }

            KeyedList {
                id: faces

                rows: App.welcome.trayFaces
            }

            Repeater {
                model: faces.model

                Place {
                    id: face

                    required property string key
                    readonly property var artist: faces.byKey[key]

                    ArtTile {
                        anchors.fill: parent
                        anchors.margins: 2.5
                        radius: width / 2
                        source: face.artist.artworkUrl
                        artworkId: "artist:" + face.artist.title
                    }
                }
            }

            Repeater {
                model: App.welcome.missing

                Place {
                    border.width: 1.5
                    border.color: Theme.strokeStrong
                }
            }
        }

        AppText {
            Layout.fillWidth: true
            text: App.welcome.hint
            font: Theme.welcomeHint
            color: App.welcome.status !== "" ? Theme.danger : Theme.fgSecondary
            elide: Text.ElideRight
        }

        T.Button {
            id: next

            implicitHeight: 44
            implicitWidth: Math.max(164, label.implicitWidth + 2 * 24)
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            enabled: App.welcome.canContinue
            Accessible.name: App.welcome.nextLabel
            onClicked: App.welcome.next()

            HoverHandler { cursorShape: Qt.PointingHandCursor }

            contentItem: AppText {
                id: label

                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: App.welcome.nextLabel
                font: Theme.welcomeNext
                color: next.enabled ? Theme.accentInk : Theme.fgSecondary
            }

            background: ButtonSurface {
                radius: height / 2
                color: !next.enabled ? Theme.mixSrgb(Theme.fg, "transparent", 0.07)
                    : next.hovered ? Theme.mixSrgb(Theme.accentColor, Theme.fg, 0.92) : Theme.accentColor
                focusShown: next.visualFocus
            }
        }
    }

    // One place in the row of faces, edged so that they overlap cleanly.
    component Place: Rectangle {
        width: 36
        height: 36
        radius: 18
        color: foot.color
        border.width: 2.5
        border.color: foot.color
    }
}
