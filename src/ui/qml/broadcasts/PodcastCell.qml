import QtQuick
import LastMusicPlayer

// A podcast in a grid of them.
Item {
    id: cell

    required property int index
    required property string title
    required property string subtitle
    required property url artworkUrl
    required property string artworkId
    required property BroadcastGrid grid
    // How far it still has to rise into its place.
    property real rise: 0

    signal clicked()
    signal menuRequested(point at, bool fromKeyboard)

    width: grid.cellWidth
    height: grid.cellHeight

    Card {
        anchors.left: parent.left
        y: cell.rise
        width: cell.grid.cardWidth
        title: cell.title
        subtitle: cell.subtitle
        artworkUrl: cell.artworkUrl
        artworkId: cell.artworkId
        onClicked: cell.clicked()
        onMenuRequested: (at, fromKeyboard) => cell.menuRequested(at, fromKeyboard)
    }
}
