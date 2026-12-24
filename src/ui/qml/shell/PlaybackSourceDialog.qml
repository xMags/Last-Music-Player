import QtQuick
import LastMusicPlayer

// Shown when a song was asked to play while the music source only finds
// music (App.source.playbackSourceNeeded): offers the two sources that play.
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
        confirmLabel: qsTr("Sign in")
        alternativeLabel: qsTr("Use an API key")
        onConfirmed: {
            if (App.source.signedIn)
                App.source.choose("Account")
            else
                signIn.open()
        }
        onAlternativeChosen: {
            App.source.choose("ApiKey")
            // The API key form lives in Settings.
            App.navigator.openView(Route.Settings)
        }
    }

    SignInDialog {
        id: signIn
    }
}
