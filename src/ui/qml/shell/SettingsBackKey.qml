import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// Escape goes from a topic of Settings up to the list of them. An open menu or dialog closes
// first.
Item {
    id: backKey

    // Something else has the keys.
    property bool blocked: false

    readonly property bool onTopic: App.navigator.currentKind === Route.Settings
        && App.navigator.current.param("topic") !== ""

    Shortcut {
        sequence: "Escape"
        enabled: backKey.onTopic && !backKey.blocked && !backKey.T.Overlay.overlay.visible
        onActivated: App.navigator.openSettings()
    }
}
