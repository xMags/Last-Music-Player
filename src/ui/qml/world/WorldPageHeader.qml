import QtQuick
import LastMusicPlayer

// The title, below the bar's Back, over the pages behind Home's countries.
Column {
    id: header

    required property string title

    topPadding: Theme.pageBarHeight + 12
    bottomPadding: 22

    AppText {
        width: header.width
        text: header.title
        font: Theme.viewTitle
        color: Theme.fg
        elide: Text.ElideRight
        Accessible.role: Accessible.Heading

        PageHeading {
            anchors.bottom: parent.bottom
            hasBack: true
            title: header.title
            onBackClicked: App.navigator.back()
        }
    }
}
