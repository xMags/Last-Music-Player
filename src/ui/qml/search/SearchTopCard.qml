import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The top result (.search-top-card, views.css 1945-2040): on a glass panel
// tinted by its cover, the cover (round for an artist) with the title and one
// line saying what it is under it ("Playlist", "Album · Pritam", "Song ·
// Atif Aslam"), all centred. A song's Like sits in the panel's top-right
// corner so the title stays centred. A song plays; anything else opens. The
// cover answers the pointer anywhere on the panel (CardFrame). While the top
// result is still being looked for, placeholders stand on the same panel.
T.AbstractButton {
    id: card

    readonly property bool pending: App.search.topPending

    // --top-cover; the panel is 240px wide inside 14px of padding and a 1px
    // border, wider than the cover so the text has room.
    readonly property int coverSize: 136
    readonly property int panelPadding: 14
    readonly property int textWidth: 240
    readonly property string line: [App.search.topPill, App.search.topDetail]
        .filter(part => part !== "").join(" · ")

    signal menuRequested(point at, bool fromKeyboard)

    implicitWidth: textWidth + 2 * (panelPadding + 1)
    implicitHeight: coverSize + 8 + titleText.implicitHeight + lineText.implicitHeight + 2 * (panelPadding + 1)
    enabled: !card.pending
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: App.search.topKind === "song" ? qsTr("Play %1").arg(App.search.topTitle)
                                                   : qsTr("Open %1").arg(App.search.topTitle)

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

    background: Rectangle {
        radius: 12
        color: card.hovered ? Theme.rowHover : Theme.surfaceAlt

        ColorFade on color {}
        border.width: 1
        border.color: Theme.stroke

        // The cover's colours, faint, cut to the corners inside the border.
        RoundedClip {
            anchors.fill: parent
            anchors.margins: 1
            radius: 12 - 1
            opacity: 0.32

            Image {
                anchors.fill: parent
                source: App.search.topArtworkUrl
                sourceSize.width: 12
                sourceSize.height: 12
                fillMode: Image.Stretch
                smooth: true
                asynchronous: true
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: 12
            gradient: Gradient {
                orientation: Gradient.Vertical
                GradientStop { position: 0.3; color: "transparent" }
                GradientStop { position: 1; color: Qt.alpha(Theme.surfaceAlt, 0.7) }
            }
        }

        FocusRing {
            shown: card.visualFocus
        }
    }

    contentItem: Item {
        // The cover and the text, centred both ways in the panel.
        Column {
            anchors.centerIn: parent
            width: Math.min(card.textWidth, parent.width - 2 * (card.panelPadding + 1))
            spacing: 0

            Item {
                anchors.horizontalCenter: parent.horizontalCenter
                width: card.coverSize
                height: card.coverSize + 8

                CardFrame {
                    id: cover

                    width: card.coverSize
                    height: card.coverSize
                    hovered: card.hovered
                    pointerAt: cover.mapFromItem(card, pointer.point.position)
                    radius: App.search.topKind === "artist" ? width / 2 : Theme.radiusXl

                    ArtTile {
                        anchors.fill: parent
                        radius: cover.radius
                        source: App.search.topArtworkUrl
                        artworkId: App.search.topArtworkId
                        pending: card.pending
                    }
                }
            }

            SkeletonLine {
                width: parent.width
                visible: card.pending
                horizontalAlignment: Text.AlignHCenter
                font: titleText.font
                lineHeight: titleText.lineHeight
                lineHeightMode: titleText.lineHeightMode
                barWidth: 150
                strong: true
            }

            SkeletonLine {
                width: parent.width
                visible: card.pending
                horizontalAlignment: Text.AlignHCenter
                font: lineText.font
                lineHeight: lineText.lineHeight
                lineHeightMode: lineText.lineHeightMode
                barWidth: 100
            }

            AppText {
                id: titleText

                width: parent.width
                visible: !card.pending
                horizontalAlignment: Text.AlignHCenter
                text: App.search.topTitle
                font: Theme.searchTopTitle
                lineHeight: Theme.lineHeightSearchTopTitle
                lineHeightMode: Text.FixedHeight
                color: Theme.fg
                elide: Text.ElideRight
            }

            AppText {
                id: lineText

                width: parent.width
                visible: !card.pending
                horizontalAlignment: Text.AlignHCenter
                text: Direction.parts(card.line)
                font: Theme.searchTopKind
                lineHeight: Theme.lineHeightSearchTopKind
                lineHeightMode: Text.FixedHeight
                color: Theme.fgSecondary
                elide: Text.ElideRight
            }
        }

        IconButton {
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.topMargin: 8
            anchors.rightMargin: 8
            visible: App.search.topKind === "song"
            implicitWidth: 32
            implicitHeight: 32
            iconName: App.search.topLiked ? "heart-fill" : "heart"
            iconSize: 20
            active: App.search.topLiked
            Accessible.name: App.search.topLiked ? qsTr("Remove from Liked Songs") : qsTr("Add to Liked Songs")
            onClicked: App.search.likeTop()
        }
    }
}
