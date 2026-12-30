import QtQuick
import LastMusicPlayer

// Below the lyrics: who wrote the song, and the button for how its lines are said.
Item {
    id: notes

    readonly property bool isEmpty: App.lyricsNotes.writers === "" && !App.lyricsNotes.canPronounce

    implicitHeight: isEmpty ? 0 : Math.max(words.height, credit.implicitHeight) + 2 * 12
    visible: !isEmpty

    // A name could look like markup.
    function plain(text: string): string {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;")
    }

    Rectangle {
        width: parent.width
        height: 1
        color: Theme.stroke
    }

    AppText {
        id: credit

        x: Direction.place(0, width, notes.width)
        anchors.verticalCenter: parent.verticalCenter
        width: notes.width - (words.visible ? words.width + 12 : 0)
        visible: App.lyricsNotes.writers !== ""
        //: The words between <b> and </b> stand out; %1 is one name or more.
        text: qsTr("<b>Written by</b> %1").arg(notes.plain(App.lyricsNotes.writers))
            .replace("<b>", "<font color=\"" + Theme.fg + "\">").replace("</b>", "</font>")
        textFormat: Text.StyledText
        wrapMode: Text.Wrap
        maximumLineCount: 3
        elide: Text.ElideRight
        font: Theme.trackArtist
        color: Theme.fgSecondary
    }

    IconButton {
        id: words

        x: Direction.place(notes.width - width, width, notes.width)
        anchors.verticalCenter: parent.verticalCenter
        width: 40
        height: 40
        visible: App.lyricsNotes.canPronounce
        iconName: "lyrics-language"
        iconSize: 22
        opened: App.lyricsNotes.pronounces
        text: qsTr("Pronunciation")
        onClicked: {
            App.lyricsNotes.prepareMenu()
            menu.openAbove(words)
        }

        ActionMenu {
            id: menu

            trailingCheck: true
            items: App.lyricsNotes.menu
            onTriggered: itemId => App.lyricsNotes.choose(itemId)
        }
    }
}
