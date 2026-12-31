pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A card that is all picture: its words stand on the picture's foot, a small
// label over the name and a line or two under it. The picture is the one at
// `artworkUrl`, or an item of the card's own (`picture`). It answers the
// pointer as every card does (CardFrame).
T.AbstractButton {
    id: card

    property url artworkUrl
    property string artworkId: ""
    // Fills the card instead of the picture at `artworkUrl`, with round corners of its own
    // unless it is `layered`.
    property Component picture: null
    // `picture` is several square layers: the card rounds them all at once. Were each round
    // by itself, the lower ones would show as a rim through the upper ones' soft corners.
    property bool layered: false
    property string label: ""
    property string title: ""
    property string subtitle: ""
    property int subtitleLines: 2
    property int titleSize: 19
    // Darkens the foot, so the words read over any picture; not for a picture
    // that is already dark there.
    property bool shaded: true
    property bool hasMenu: false
    // From the card's sides to its words.
    property int inset: 14
    readonly property HoverRise rise: HoverRise { lifted: pointer.hovered && card.enabled }

    signal menuRequested(point at, bool fromKeyboard)

    implicitWidth: 184
    implicitHeight: 184
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: card.label === "" ? card.title : card.title + ", " + card.label

    // A card without a menu ignores the right button and the Menu key too.
    Keys.onMenuPressed: {
        if (card.hasMenu)
            card.menuRequested(Qt.point(width / 2, height / 2), true)
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        enabled: card.hasMenu
        onTapped: eventPoint => card.menuRequested(eventPoint.position, false)
    }

    HoverHandler {
        id: pointer

        cursorShape: card.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    // Where the picture was, in case this opens a page whose header shows it (the cover
    // flight). Noted before the owner's handler navigates.
    onClicked: card.notePress(frame.mapToItem(null, 0, 0, frame.width, frame.height))

    function notePress(place: rect) {
        if (card.artworkUrl.toString() === "")
            return
        const artworkId = card.artworkId !== "" ? card.artworkId : card.title
        App.coverFlight.notePress(place, card.artworkUrl, artworkId, false)
    }

    contentItem: Item {
        CardFrame {
            id: frame

            anchors.fill: parent
            hovered: pointer.hovered
            rise: card.rise
            pointerAt: pointer.point.position
            radius: Theme.radius2xl
            overflows: card.layered

            Loader {
                anchors.fill: parent
                sourceComponent: card.picture ?? artwork
            }

            Component {
                id: artwork

                ArtTile {
                    source: card.artworkUrl
                    artworkId: card.artworkId !== "" ? card.artworkId : card.title
                    radius: Theme.radius2xl
                }
            }

            Rectangle {
                anchors.fill: parent
                anchors.topMargin: parent.height * 0.45
                visible: card.shaded
                bottomLeftRadius: Theme.radius2xl
                bottomRightRadius: Theme.radius2xl
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.rgba(6 / 255, 10 / 255, 22 / 255, 0) }
                    GradientStop { position: 0.45; color: Qt.rgba(6 / 255, 10 / 255, 22 / 255, 0.5) }
                    GradientStop { position: 1; color: Qt.rgba(6 / 255, 10 / 255, 22 / 255, 0.78) }
                }
            }
        }

        FocusRing {
            anchors.fill: parent
            transform: card.rise
            shown: card.visualFocus
            controlRadius: Theme.radius2xl
        }

        Column {
            transform: card.rise
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: card.inset
            anchors.rightMargin: card.inset
            anchors.bottomMargin: card.inset - 1
            spacing: 2

            AppText {
                width: parent.width
                visible: card.label !== ""
                text: card.label
                font.pixelSize: 12
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                color: Qt.rgba(1, 1, 1, 0.85)
            }

            AppText {
                width: parent.width
                text: card.title
                font.family: Theme.fontDisplay
                font.pixelSize: card.titleSize
                font.weight: Font.Bold
                font.letterSpacing: Theme.letterSpacing(-card.titleSize * 0.02)
                lineHeight: 1.08
                maximumLineCount: 2
                wrapMode: Text.Wrap
                elide: Text.ElideRight
                color: "white"
            }

            AppText {
                width: parent.width
                visible: card.subtitle !== ""
                text: Direction.parts(card.subtitle)
                font.pixelSize: 13
                maximumLineCount: card.subtitleLines
                wrapMode: Text.Wrap
                elide: Text.ElideRight
                color: Qt.rgba(1, 1, 1, 0.9)
            }
        }
    }

    // Arrives in the page cascade when the page has just opened.
    CascadeIn {
        target: card.contentItem
    }
}
