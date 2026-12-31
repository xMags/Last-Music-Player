import QtQuick
import LastMusicPlayer

// The top of a page behind a "See all" of the Podcasts page: the title, below the
// bar's Back, and what to say when the list is empty.
Column {
    id: head

    property string title: ""
    property string emptyText: ""
    property bool isEmpty: false
    default property alias parts: body.data

    topPadding: Theme.pageBarHeight + 12

    AppText {
        bottomPadding: 18
        anchors.left: parent.left
        text: head.title
        font: Theme.viewTitle
        color: Theme.fg
        Accessible.role: Accessible.Heading

        PageHeading {
            anchors.bottom: parent.bottom
            hasBack: true
            title: head.title
            onBackClicked: App.navigator.back()
        }
    }

    Column {
        id: body

        width: parent.width
    }

    EmptyState {
        width: parent.width
        visible: head.isEmpty
        iconName: "nav-podcasts"
        text: head.emptyText
    }
}
