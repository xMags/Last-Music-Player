import QtQuick
import LastMusicPlayer

// Shown when a song was asked to play while the music source only finds
// music (App.source.playbackSourceNeeded): offers the sources that play.
Item {
    id: root

    Connections {
        target: App.source

        function onPlaybackSourceNeeded() {
            question.open()
        }
    }

    ConfirmDialog {
        id: question

        title: qsTr("Add a playback source")
        description: qsTr("Melometa finds music but doesn't play it. Choose where your songs should play from.")
        choices: App.source.signInOffered ? [qsTr("Add a playback addon"), qsTr("Sign in")]
                                          : [qsTr("Add a playback addon")]
        onChoiceMade: index => [addon, signIn][index].open()
    }

    AddAddonDialog {
        id: addon
    }

    SignInDialog {
        id: signIn
    }
}
