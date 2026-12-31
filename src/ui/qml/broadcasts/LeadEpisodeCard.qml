import QtQuick
import LastMusicPlayer

// The first thing to go on with on the Podcasts page: a large card in the colours of
// the episode's cover. It plays or pauses wherever it is pressed; its button says so,
// and is there for the keyboard. The podcast's name opens the podcast.
Item {
    id: card

    required property string title
    required property string podcast
    required property url artworkUrl
    required property string artworkId
    required property string timeText
    required property real progress
    required property bool started
    required property bool playing
    // Little room: a smaller cover and title.
    property bool narrow: false

    readonly property int padding: 24
    // Leaves the words what their button needs.
    readonly property int coverSize: Math.min(narrow ? 180 : 220, width - 2 * padding - columnGap - 150)
    readonly property int columnGap: narrow ? 20 : 26
    readonly property string action: started ? qsTr("Continue") : qsTr("Play")

    signal playRequested()
    signal podcastRequested()
    signal menuRequested(point at, bool fromKeyboard)

    implicitHeight: Math.max(220, words.height + 12 + foot.height) + 2 * padding

    Keys.onMenuPressed: card.menuRequested(Qt.point(width / 2, height / 2), true)

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => card.menuRequested(eventPoint.position, false)
    }

    HoverHandler {
        id: pointer
    }

    HoverRise {
        id: rise

        lifted: pointer.hovered
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: card.playRequested()
    }

    CoverGround {
        id: ground

        transform: rise
        anchors.fill: parent
        cover: card.artworkUrl
        glowCentre: Qt.point(Direction.place(0.24 * width, 0, width), 0.4 * height)
        glowRadius: Qt.size(520, 340)
    }

    // The cover's shadow falls on the card only.
    Item {
        anchors.fill: parent
        transform: rise
        visible: !Theme.highContrast
        clip: true

        AppRectangularShadow {
            x: cover.x
            y: cover.y
            width: cover.width
            height: cover.height
            offset.y: 14
            blur: 34
            color: Qt.rgba(0, 0, 0, 0.32)
            radius: cover.radius
        }
    }

    ArtTile {
        id: cover

        transform: rise
        anchors.left: parent.left
        anchors.leftMargin: card.padding
        y: card.padding
        width: card.coverSize
        height: card.coverSize
        radius: 16
        source: card.artworkUrl
        artworkId: card.artworkId
    }

    Column {
        id: words

        transform: rise
        anchors.left: cover.right
        anchors.leftMargin: card.columnGap
        anchors.right: parent.right
        anchors.rightMargin: card.padding
        y: card.padding
        spacing: 6

        LinkButton {
            id: podcastLink

            anchors.left: parent.left
            width: Math.min(implicitWidth, parent.width)
            text: card.podcast
            labelFont: Theme.episodeLabel
            labelColor: podcastLink.hovered ? ground.ink : ground.quietInk
            focusColor: ground.ink
            onClicked: card.podcastRequested()
        }

        AppText {
            width: parent.width
            text: card.title
            font: card.narrow ? Theme.leadTitleSmall : Theme.leadTitle
            lineHeight: card.narrow ? Theme.lineHeightLeadTitleSmall : Theme.lineHeightLeadTitle
            lineHeightMode: Text.FixedHeight
            color: ground.ink
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            Accessible.role: Accessible.Heading
        }
    }

    Column {
        id: foot

        transform: rise
        anchors.left: words.left
        anchors.right: words.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: card.padding
        spacing: 14

        Row {
            width: parent.width
            spacing: 12

            EpisodeProgress {
                anchors.verticalCenter: parent.verticalCenter
                visible: card.started
                width: parent.width - time.width - parent.spacing
                progress: card.progress
                ink: ground.ink
            }

            AppText {
                id: time

                text: card.timeText
                font: Theme.episodeLabel
                lineHeight: Theme.lineHeightEpisodeLabel
                lineHeightMode: Text.FixedHeight
                color: ground.quietInk
            }
        }

        WhitePill {
            anchors.left: parent.left
            text: card.playing ? qsTr("Pause") : card.action
            playing: card.playing
            ink: Theme.highContrast ? Theme.accentInk : ground.edge
            onClicked: card.playRequested()
        }
    }
}
