import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The top result: its cover, its name and a line saying what it is ("Album · Pritam"), on
// the cover's own colours, darkened for the text. A song has its Like in the corner and a
// play button at the end, and plays; anything else opens. The cover answers the pointer
// anywhere on the card (CardFrame). While the top result is still being looked for,
// placeholders stand on the same card.
T.AbstractButton {
    id: card

    readonly property bool pending: App.search.topPending
    readonly property bool song: App.search.topKind === "song"
    readonly property int coverSize: 132
    readonly property int margin: 20
    readonly property real cornerRadius: 14
    readonly property string line: [App.search.topPill, App.search.topDetail]
        .filter(part => part !== "").join(" · ")

    signal menuRequested(point at, bool fromKeyboard)

    implicitWidth: 330
    implicitHeight: 256
    enabled: !card.pending
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: song ? qsTr("Play %1").arg(App.search.topTitle) : qsTr("Open %1").arg(App.search.topTitle)

    // A song plays; anything else opens a page whose header shows the cover (the cover flight).
    onClicked: {
        if (App.search.topKind !== "song" && App.search.topArtworkUrl.toString() !== "")
            App.coverFlight.notePress(cover.mapToItem(null, 0, 0, cover.width, cover.height), App.search.topArtworkUrl,
                                      App.search.topArtworkId, App.search.topKind === "artist")
    }

    Keys.onMenuPressed: card.menuRequested(Qt.point(width / 2, height / 2), true)

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => card.menuRequested(eventPoint.position, false)
    }

    HoverHandler {
        id: pointer

        enabled: card.enabled
        cursorShape: Qt.PointingHandCursor
    }

    background: Item {
        Rectangle {
            anchors.fill: parent
            visible: card.pending
            radius: card.cornerRadius
            color: Theme.surfaceAlt
        }

        RoundedClip {
            anchors.fill: parent
            visible: !card.pending
            radius: card.cornerRadius

            Rectangle {
                anchors.fill: parent
                color: "#26262b"
            }

            CoverWash {
                anchors.fill: parent
                source: App.search.topArtworkUrl
            }

            Rectangle {
                anchors.fill: parent
                color: Qt.rgba(0, 0, 0, card.hovered ? 0.48 : 0.54)

                ColorFade on color {}
            }
        }

        FocusRing {
            shown: card.visualFocus
            controlRadius: card.cornerRadius
        }
    }

    contentItem: Item {
        CardFrame {
            id: cover

            x: Direction.place(card.margin, width, parent.width)
            y: card.margin
            width: card.coverSize
            height: card.coverSize
            hovered: card.hovered
            pointerAt: cover.mapFromItem(card, pointer.point.position)
            radius: App.search.topKind === "artist" ? width / 2 : 10

            ArtTile {
                anchors.fill: parent
                radius: cover.radius
                source: App.search.topArtworkUrl
                artworkId: App.search.topArtworkId
                pending: card.pending
            }
        }

        Column {
            id: words

            x: Direction.place(card.margin, width, parent.width)
            anchors.bottom: parent.bottom
            anchors.bottomMargin: card.margin
            width: parent.width - 2 * card.margin - (play.visible ? play.width + 14 : 0)

            SkeletonLine {
                width: parent.width
                visible: card.pending
                font: Theme.leadTitleSmall
                lineHeight: Theme.lineHeightLeadTitleSmall
                lineHeightMode: Text.FixedHeight
                barWidth: 180
                strong: true
            }

            SkeletonLine {
                width: parent.width
                visible: card.pending
                font: Theme.searchTopKind
                lineHeight: Theme.lineHeightSearchTopKind
                lineHeightMode: Text.FixedHeight
                barWidth: 110
            }

            AppText {
                width: parent.width
                visible: !card.pending
                text: App.search.topTitle
                font: Theme.leadTitleSmall
                lineHeight: Theme.lineHeightLeadTitleSmall
                lineHeightMode: Text.FixedHeight
                color: "white"
                elide: Text.ElideRight
                maximumLineCount: 1
            }

            AppText {
                width: parent.width
                visible: !card.pending
                text: Direction.parts(card.line)
                font: Theme.searchTopKind
                lineHeight: Theme.lineHeightSearchTopKind
                lineHeightMode: Text.FixedHeight
                color: Qt.rgba(1, 1, 1, 0.78)
                elide: Text.ElideRight
            }
        }

        // The whole card plays the song; this says so.
        Rectangle {
            id: play

            x: Direction.place(parent.width - width - card.margin, width, parent.width)
            anchors.bottom: parent.bottom
            anchors.bottomMargin: card.margin
            visible: card.song && !card.pending
            width: 46
            height: 46
            radius: 23
            color: "white"
            scale: card.hovered && !Motion.reduced ? 1.05 : 1

            Behavior on scale {
                NumberAnimation { duration: Motion.chipFade; easing: Motion.ease }
            }

            Icon {
                anchors.centerIn: parent
                name: "player-play"
                size: 24
                color: "#111114"
            }
        }

        IconButton {
            x: Direction.place(parent.width - width - 12, width, parent.width)
            y: 12
            visible: card.song && !card.pending
            implicitWidth: 34
            implicitHeight: 34
            ink: "white"
            iconName: App.search.topLiked ? "heart-fill" : "heart"
            iconSize: 20
            active: App.search.topLiked
            Accessible.name: App.search.topLiked ? qsTr("Remove from Liked Songs") : qsTr("Add to Liked Songs")
            onClicked: App.search.likeTop()
        }
    }
}
