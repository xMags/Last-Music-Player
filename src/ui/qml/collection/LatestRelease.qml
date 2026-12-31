import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// An artist's newest release as a wide card: its cover, when it came out, its name and what
// it is.
T.AbstractButton {
    id: card

    required property string title
    required property string subtitle
    required property url artworkUrl
    required property string artworkId
    required property string releaseDate
    required property string trackCount
    property pageLook look

    signal menuRequested(point at, bool fromKeyboard)

    readonly property string facts: {
        const songs = trackCount !== "" ? qsTr("%n song(s)", "", Number(trackCount)) : ""
        return [subtitle, songs].filter(part => part !== "").join(" · ")
    }

    implicitHeight: 174
    padding: 15
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: card.title
    Keys.onReturnPressed: card.clicked()
    Keys.onEnterPressed: card.clicked()
    Keys.onMenuPressed: card.menuRequested(Qt.point(width / 2, height / 2), true)

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => card.menuRequested(eventPoint.position, false)
    }

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    HoverRise {
        id: rise

        lifted: card.hovered
    }

    contentItem: RowLayout {
        transform: rise
        spacing: 18

        ArtTile {
            Layout.preferredWidth: 144
            Layout.preferredHeight: 144
            radius: 8
            source: card.artworkUrl
            artworkId: card.artworkId
        }

        Column {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 4

            AppText {
                width: parent.width
                visible: text !== ""
                text: card.releaseDate
                font: Theme.collectionInfo
                color: card.look.quiet
                elide: Text.ElideRight
            }

            AppText {
                width: parent.width
                text: card.title
                font.family: Theme.collectionTitle.family
                font.weight: Font.DemiBold
                font.pixelSize: 16
                color: card.look.text
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
            }

            AppText {
                width: parent.width
                visible: text !== ""
                text: Direction.parts(card.facts)
                font: Theme.collectionInfo
                color: card.look.quiet
                elide: Text.ElideRight
            }
        }
    }

    background: ButtonSurface {
        transform: rise
        radius: 14
        color: card.hovered ? card.look.rowHover : Qt.alpha(card.look.text, 0.06)
        border.width: 1
        border.color: card.look.line
        focusShown: card.visualFocus
    }
}
