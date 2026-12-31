import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// A row under the search box: words to search for, or a song, an artist, an album or a
// playlist with its cover. At its end, while it is pointed at, the way to take it off the
// recent searches, or to its menu.
T.AbstractButton {
    id: row

    required property int index
    required property string kind
    required property string title
    required property string styledTitle
    required property string detail
    required property url artworkUrl
    required property string artworkId
    required property bool round

    // Enter picks it.
    property bool chosen: false
    // One of the recent searches.
    property bool removable: false

    readonly property bool words: kind === "words"
    readonly property int coverSide: 42

    signal removeRequested()
    signal menuRequested(point at, bool fromKeyboard)

    implicitHeight: words ? 42 : coverSide + 2 * 7
    leftPadding: 10
    rightPadding: 8
    hoverEnabled: true
    // The caret stays in the box.
    focusPolicy: Qt.NoFocus
    Accessible.name: words ? title : title + ", " + detail
    Accessible.selected: chosen

    TapHandler {
        acceptedButtons: Qt.RightButton
        enabled: !row.words
        onTapped: eventPoint => row.menuRequested(eventPoint.position, false)
    }

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: 10
        color: row.chosen ? Theme.accentSel : "transparent"

        HoverTint {
            radius: parent.radius
            shown: row.hovered && !row.chosen
        }
    }

    contentItem: RowLayout {
        spacing: 14

        Item {
            Layout.preferredWidth: row.coverSide
            Layout.fillHeight: true

            Icon {
                anchors.centerIn: parent
                visible: row.words
                name: row.removable ? "history" : "browse"
                size: 17
                color: Theme.fgTertiary
            }

            ArtTile {
                anchors.centerIn: parent
                visible: !row.words
                width: row.coverSide
                height: row.coverSide
                radius: row.round ? width / 2 : 6
                source: row.artworkUrl
                artworkId: row.artworkId
            }
        }

        Column {
            Layout.fillWidth: true
            Layout.minimumWidth: 0

            AppText {
                width: parent.width
                text: row.words && !row.removable ? row.styledTitle : row.title
                textFormat: row.words && !row.removable ? Text.StyledText : Text.PlainText
                font: row.words ? Theme.body : Theme.trackTitle
                lineHeight: Theme.lineHeightTrackTitle
                lineHeightMode: Text.FixedHeight
                color: Theme.fg
                elide: Text.ElideRight
                maximumLineCount: 1
            }

            AppText {
                width: parent.width
                visible: !row.words
                text: Direction.parts(row.detail)
                font: Theme.trackArtist
                lineHeight: Theme.lineHeightTrackArtist
                lineHeightMode: Text.FixedHeight
                color: Theme.fgTertiary
                elide: Text.ElideRight
            }
        }

        IconButton {
            id: end

            visible: row.removable || !row.words
            opacity: row.hovered || row.chosen ? 1 : 0
            focusPolicy: Qt.NoFocus
            shape: IconButton.Round
            implicitWidth: 28
            implicitHeight: 28
            iconName: row.removable ? "close" : "more"
            iconSize: 14
            Accessible.name: (row.removable ? qsTr("Remove %1") : qsTr("More options for %1")).arg(row.title)
            onClicked: {
                if (row.removable)
                    row.removeRequested()
                else
                    row.menuRequested(end.mapToItem(row, end.width / 2, end.height), false)
            }

            Behavior on opacity {
                enabled: !Motion.reduced
                NumberAnimation { duration: Motion.controlFade; easing: Motion.ease }
            }
        }
    }
}
