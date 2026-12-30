import QtQuick
import LastMusicPlayer

// The name over one group of a Library page.
AppText {
    // The first group stands at the page's top.
    property bool first: false

    topPadding: first ? 0 : 38
    bottomPadding: 14
    font: Theme.sectionTitle
    color: Theme.fg
    elide: Text.ElideRight
}
