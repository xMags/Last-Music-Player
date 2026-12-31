pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// An album or a playlist of the Library: its cover with the name and a line below. Pointed
// at, the cover rises and dims under Play and "...".
T.AbstractButton {
    id: cover

    required property string kind
    required property string key
    required property string title
    required property string subtitle
    required property url artworkUrl
    required property string artworkId

    // What the picture is known by to the page it opens.
    readonly property string pictureId: artworkId !== "" ? artworkId : title
    readonly property bool lit: hovered || play.activeFocus || more.activeFocus
    readonly property int radius: 10

    signal menuRequested(point at, bool fromKeyboard)

    implicitWidth: 165
    implicitHeight: width + 9 + 22 + 18
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: subtitle !== "" ? qsTr("%1, %2").arg(title).arg(subtitle) : title

    Keys.onMenuPressed: cover.menuRequested(Qt.point(width / 2, width / 2), true)
    onClicked: {
        if (cover.artworkUrl.toString() !== "")
            App.coverFlight.notePress(picture.mapToItem(null, 0, 0, picture.width, picture.height), cover.artworkUrl,
                                      cover.pictureId, false)
        App.library.openCollection(cover.kind, cover.key, cover.title)
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => cover.menuRequested(eventPoint.position, false)
    }

    HoverHandler {
        id: pointer

        cursorShape: Qt.PointingHandCursor
    }

    HoverRise {
        id: rise

        lifted: pointer.hovered
    }

    component OverButton: IconButton {
        y: picture.height - height - 10
        transform: rise
        implicitWidth: 34
        shape: IconButton.Overlay
        iconSize: 15
        opacity: cover.lit ? 1 : 0

        Behavior on opacity {
            enabled: !Motion.reduced
            NumberAnimation { duration: Motion.controlFade; easing: Motion.ease }
        }
    }

    contentItem: Item {
        HoverShadow {
            anchors.fill: picture
            transform: rise
            lifted: pointer.hovered
            radius: cover.radius
        }

        ArtTile {
            id: picture

            transform: rise
            width: cover.width
            height: width
            radius: cover.radius
            source: cover.artworkUrl
            artworkId: cover.pictureId

            Rectangle {
                anchors.fill: parent
                radius: cover.radius
                color: "black"
                opacity: cover.lit ? 0.25 : 0

                Behavior on opacity {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: Motion.controlFade; easing: Motion.ease }
                }
            }

            FocusRing {
                shown: cover.visualFocus
                controlRadius: cover.radius
            }
        }

        OverButton {
            id: play

            x: Direction.place(10, width, cover.width)
            iconName: "play"
            Accessible.name: qsTr("Play %1").arg(cover.title)
            onClicked: App.library.playCollection(cover.kind, cover.key)
        }

        OverButton {
            id: more

            x: Direction.place(cover.width - width - 10, width, cover.width)
            iconName: "more"
            Accessible.name: qsTr("More options for %1").arg(cover.title)
            onClicked: cover.menuRequested(more.mapToItem(cover, 0, more.height + 4), false)
        }

        AppText {
            id: nameText

            y: cover.width + 9
            width: cover.width
            text: cover.title
            font: Theme.cardTitle
            lineHeight: Theme.lineHeightCardTitle
            lineHeightMode: Text.FixedHeight
            color: Theme.fg
            elide: Text.ElideRight
        }

        AppText {
            y: nameText.y + nameText.height
            width: cover.width
            text: Direction.parts(cover.subtitle)
            font: Theme.cardSubtitle
            lineHeight: Theme.lineHeightCardSubtitle
            lineHeightMode: Text.FixedHeight
            color: Theme.fgSecondary
            elide: Text.ElideRight
        }
    }

    CascadeIn {
        target: cover.contentItem
    }
}
