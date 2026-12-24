import QtQuick
import LastMusicPlayer

// Adds a playback addon by its address and key. Stays open with the reason
// when it could not be added.
TextPromptDialog {
    id: dialog

    title: qsTr("Add a playback addon")
    description: qsTr("Songs you find play through it. Only add an addon you run yourself or trust.")
    fieldLabel: qsTr("Address")
    placeholderText: "http://127.0.0.1:4680"
    secretLabel: qsTr("Key")
    submitLabel: qsTr("Add")
    busyLabel: qsTr("Checking…")

    onAboutToShow: {
        text = ""
        secret = ""
    }
    onClosed: secret = ""
    onSubmitted: value => {
        busy = true
        App.addons.addPlaybackAddon(value, secret)
    }

    Connections {
        target: App.addons
        enabled: dialog.busy

        function onPlaybackAddonAdded() {
            dialog.finish()
        }

        function onAddFailed(message) {
            dialog.busy = false
            dialog.errorText = message
        }
    }
}
