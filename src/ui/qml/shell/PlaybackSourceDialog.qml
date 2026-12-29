pragma ComponentBehavior: Bound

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
        onChoiceMade: index => {
            if (index === 0)
                addon.active = true
            else
                signIn.active = true
        }
    }

    // Most sessions never need either setup screen. Keep only the question
    // ready, and let each dialog finish closing before releasing it.
    Loader {
        id: addon

        active: false
        sourceComponent: AddAddonDialog {
            Component.onCompleted: open()
            onClosed: addon.active = false
        }
    }

    Loader {
        id: signIn

        active: false
        sourceComponent: SignInDialog {
            Component.onCompleted: open()
            onClosed: signIn.active = false
        }
    }
}
