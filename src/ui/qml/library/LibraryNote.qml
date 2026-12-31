import QtQuick
import LastMusicPlayer

// Says why a Library page shows nothing: what fills it, or that a search found nothing.
EmptyState {
    required property string whenEmpty
    // What the page holds.
    required property string kindIcon

    readonly property bool isSearching: App.library.findText !== ""

    iconName: isSearching ? "browse" : kindIcon
    text: isSearching ? qsTr("Nothing here matches your search.") : whenEmpty
}
