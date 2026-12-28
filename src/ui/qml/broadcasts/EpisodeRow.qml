import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// An episode on its podcast's page: its cover, its title with a line of what it is
// about, its date, and how much is left of it. Open, it has the whole description.
EpisodeButton {
    id: row

    required property string notes
    required property string notesLine
    required property string dateText

    property bool open: false
    // The first and the last row of the box round its corners; the last has no line
    // under it.
    property bool roundTop: false
    property bool roundBottom: false

    readonly property int coverSize: 44
    readonly property int factWidth: 84
    readonly property int descriptionWidth: 680
    // The date gives its room to the title in a narrow window.
    readonly property bool dateShown: width >= 560

    leftPadding: 20
    rightPadding: 20
    topPadding: 12
    bottomPadding: 12 + 1
    implicitHeight: Math.max(coverSize, words.implicitHeight) + topPadding + bottomPadding
    Accessible.description: [timeText, dateText, open ? notes : notesLine].filter(part => part !== "").join(", ")

    background: EpisodeRowBackground {
        episode: row
        focusRadius: 12
        topLeftRadius: row.roundTop ? 12 : 0
        topRightRadius: row.roundTop ? 12 : 0
        bottomLeftRadius: row.roundBottom ? 12 : 0
        bottomRightRadius: row.roundBottom ? 12 : 0

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            visible: !row.roundBottom
            color: Theme.stroke
        }
    }

    contentItem: RowLayout {
        spacing: 16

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
                color: Theme.fgSecondary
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
            color: Theme.fgSecondary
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
                color: Theme.fgSecondary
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
