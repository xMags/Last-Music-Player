import QtQuick
import LastMusicPlayer

// A titled part of the Podcasts page, with a way to all of it where it shows only some.
Column {
    id: section

    property alias title: heading.title
    property bool hasMore: false
    default property alias parts: body.data

    signal allRequested()

    topPadding: 32
    spacing: 14

    SectionHeader {
        id: heading

        width: parent.width
        linkText: section.hasMore ? qsTr("See all ›") : ""
        linkFont: Theme.episodeLabel
        onLinkClicked: section.allRequested()
    }

    Column {
        id: body

        width: parent.width
    }
}
