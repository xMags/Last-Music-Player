import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// An episode on its podcast's page: its cover, its title with a line of what it is
// about, its date, and how much is left of it, over a hairline that starts where the words
// do. Open, it has the whole description.
EpisodeButton {
    id: row

    required property string notes
    required property string notesLine
    required property string dateText
    required property pageLook look

    property bool open: false

    readonly property int coverSize: 44
    readonly property int gap: 16
    // How far the row's tint reaches past its content.
    readonly property int tintReach: 8
    readonly property int factWidth: 84
    readonly property int descriptionWidth: 680
    // The date gives its room to the title in a narrow window.
    readonly property bool dateShown: width >= 560

    topPadding: 12
    bottomPadding: 12 + 1
    implicitHeight: Math.max(coverSize, words.implicitHeight) + topPadding + bottomPadding
    Accessible.description: [timeText, dateText, open ? notes : notesLine].filter(part => part !== "").join(", ")

    background: Item {
        EpisodeRowBackground {
            anchors.fill: parent
            anchors.leftMargin: -row.tintReach
            anchors.rightMargin: -row.tintReach
            episode: row
            radius: 8
            hoverColor: row.look.rowHover
        }

        Rectangle {
            readonly property real start: row.coverSize + row.gap

            x: Direction.place(start, width, parent.width)
            anchors.bottom: parent.bottom
            width: parent.width - start
            // One pixel of the screen, as under CollectionSongRow.
            height: 1 / Math.max(1, Screen.devicePixelRatio)
            color: row.look.line
        }
    }

    contentItem: RowLayout {
        spacing: row.gap

        EpisodeCover {
            Layout.preferredWidth: row.coverSize
            Layout.preferredHeight: row.coverSize
            radius: 8
            source: row.artworkUrl
            artworkId: row.artworkId
            pointedAt: row.pointedAt
            current: row.current
            playing: row.playing
        }

        ColumnLayout {
            id: words

            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: row.open ? 6 : 2

            EpisodeTitle {
                Layout.fillWidth: true
                text: row.title
                remoteUrl: row.remoteUrl
                current: row.current
                played: row.played
                whole: row.open
                ink: row.look.text
                quietInk: row.look.quiet
            }

            AppText {
                Layout.fillWidth: true
                Layout.maximumWidth: row.open ? row.descriptionWidth : Number.POSITIVE_INFINITY
                visible: row.notesLine !== ""
                text: row.open ? row.notes : row.notesLine
                textFormat: Text.PlainText
                font: Theme.episodeText
                lineHeight: Theme.lineHeightEpisodeText
                lineHeightMode: Text.FixedHeight
                color: row.look.quiet
                wrapMode: row.open ? Text.Wrap : Text.NoWrap
                elide: row.open ? Text.ElideNone : Text.ElideRight
            }
        }

        AppText {
            Layout.preferredWidth: Math.max(row.factWidth, Math.ceil(implicitWidth))
            visible: row.dateShown
            horizontalAlignment: Text.AlignRight
            text: row.dateText
            font: Theme.episodeFact
            color: row.look.quiet
        }

        ColumnLayout {
            spacing: 5

            AppText {
                Layout.alignment: Qt.AlignRight
                Layout.preferredWidth: Math.max(row.factWidth, Math.ceil(implicitWidth))
                horizontalAlignment: Text.AlignRight
                text: row.timeText
                font: Theme.episodeFact
                lineHeight: Theme.lineHeightEpisodeFact
                lineHeightMode: Text.FixedHeight
                color: row.look.quiet
            }

            EpisodeProgress {
                Layout.alignment: Qt.AlignRight
                Layout.preferredWidth: row.factWidth
                visible: row.started
                progress: row.progress
            }
        }
    }
}
