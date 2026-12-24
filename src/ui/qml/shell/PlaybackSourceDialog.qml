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
        choices: [qsTr("Add a playback addon"), qsTr("Sign in"), qsTr("Use an API key")]
        onChoiceMade: index => [root.addAddon, root.useAccount, root.useApiKey][index]()
    }

    AddAddonDialog {
        id: addon
    }

    SignInDialog {
        id: signIn
    }

    function addAddon() {
        addon.open()
    }

    function useAccount() {
        if (App.source.signedIn)
            App.source.choose("Account")
        else
            signIn.open()
    }

    function useApiKey() {
        App.source.choose("ApiKey")
        // The API key form lives in Settings.
        App.navigator.openView(Route.Settings)
    }
}
