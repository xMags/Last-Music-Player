pragma Singleton

import QtQuick
import LastMusicPlayer

// When a cover on its way gets its loading picture: after a moment, but at once
// where placeholders with that picture have just made way for it, as it would blink.
QtObject {
    id: art

    readonly property int handover: 100
    property real placeholdersLeftAt: 0

    function notePlaceholdersLeft() {
        art.placeholdersLeftAt = Date.now()
    }

    function takesOver(): bool {
        return Date.now() - art.placeholdersLeftAt < art.handover
    }
}
