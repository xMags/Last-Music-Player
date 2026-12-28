import QtQuick
import LastMusicPlayer

// The top of a page behind a "See all" of the Podcasts page: the way back, the title,
// and what to say when the list is empty.
Column {
    id: head

    property string title: ""
    property string emptyText: ""
    property bool isEmpty: false
    default property alias parts: body.data

    topPadding: 16

    BackLink {
        id: back

        anchors.left: parent.left
        onClicked: App.navigator.back()
    }

    AppText {
        topPadding: 18
        bottomPadding: 18
        anchors.left: parent.left
        text: head.title
        font: Theme.viewTitle
        color: Theme.fg
        Accessible.role: Accessible.Heading

        PageHeading {
            anchors.bottom: parent.bottom
            backLink: back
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
