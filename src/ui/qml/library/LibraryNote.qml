import QtQuick
import LastMusicPlayer

// Says why a Library page shows nothing: what fills it, or that a search found nothing.
CompactEmptyState {
    required property string whenEmpty

    text: App.library.findText !== "" ? qsTr("Nothing here matches your search.") : whenEmpty
    compact: false
}
