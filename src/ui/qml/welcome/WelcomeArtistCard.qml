import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// An artist to follow: a round photo over the name. Picked, the photo steps back inside a
// ring of the accent and a check shows at its foot.
T.AbstractButton {
    id: card

    // {key, title, artworkUrl, picked, pending}
    required property var artist
    property bool popsIn: false
    readonly property bool picked: artist.picked

    implicitHeight: width + 12 + label.implicitHeight
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    checked: picked
    Accessible.name: artist.title
    Accessible.checkable: true
    // The button writes its own `checkable` here; it is one all the same.
    Accessible.onCheckableChanged: Accessible.checkable = true
    Accessible.checked: picked
    onClicked: App.welcome.toggleArtist(card.artist.key)

    Component.onCompleted: {
        if (popsIn && !Motion.reduced)
            pop.start()
    }

    ParallelAnimation {
        id: pop

        NumberAnimation { target: card; property: "opacity"; from: 0; to: 1; duration: 460; easing: Motion.artistPop }
        NumberAnimation { target: card; property: "scale"; from: 0.78; to: 1; duration: 460; easing: Motion.artistPop }
    }

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    contentItem: Item {
        Item {
            id: portrait

            width: card.width
            height: width
            scale: card.down && !Motion.reduced ? 0.97 : 1
            transform: HoverRise { lifted: card.hovered }

            Behavior on scale {
                NumberAnimation { duration: Motion.chipFade; easing: Motion.ease }
            }

            ArtTile {
                anchors.fill: parent
                radius: width / 2
                scale: card.picked ? 0.9 : 1
                opacity: card.artist.pending ? 0.78 : 1
                source: card.artist.artworkUrl
                artworkId: "artist:" + card.artist.title

                Behavior on scale {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: 220; easing: Motion.standard }
                }
            }

            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: "transparent"
                border.width: 3
                border.color: Theme.accentColor
                opacity: card.picked ? 1 : 0

                Behavior on opacity {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: Motion.controlFade }
                }
            }

            // The page's colour around the check cuts it out of the ring.
            Rectangle {
                x: Direction.place(portrait.width * 0.96 - width + 3, width, portrait.width)
                y: portrait.height * 0.96 - height + 3
                width: 38
                height: 38
                radius: 19
                color: Theme.page
                scale: card.picked ? 1 : 0

                Behavior on scale {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: 240; easing.type: Easing.OutBack }
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 3
                    radius: width / 2
                    color: Theme.accentColor

                    Icon {
                        anchors.centerIn: parent
                        name: "check"
                        size: 16
                        color: Theme.accentInk
                    }
                }
            }
        }

        AppText {
            id: label

            y: card.width + 12
            width: card.width
            horizontalAlignment: Text.AlignHCenter
            text: card.artist.title
            font: Theme.welcomeArtistName
            color: Theme.fg
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }

    background: Item {
        FocusRing {
            shown: card.visualFocus
            controlRadius: Theme.radiusLg
        }
    }
}
