pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Untimed lyrics with how each line is said below it.
Column {
    id: lyrics

    required property int textSize
    required property color ink

    spacing: 10

    Repeater {
        model: App.lyricsNotes.lines

        Column {
            id: line

            required property int index
            required property string modelData

            width: lyrics.width

            AppText {
                width: parent.width
                text: line.modelData
                wrapMode: Text.Wrap
                font.family: Theme.body.family
                font.pixelSize: lyrics.textSize
                color: lyrics.ink
            }

            AppText {
                width: parent.width
                visible: text !== ""
                text: App.lyricsNotes.spokenLines[line.index] ?? ""
                wrapMode: Text.Wrap
                font.family: Theme.body.family
                font.pixelSize: 15
                color: Theme.fgSecondary
            }
        }
    }
}
