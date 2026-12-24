import QtQuick
import LastMusicPlayer

// Back and the title, over the pages behind Home's countries.
Column {
    id: header

    required property string title

    topPadding: 18
    bottomPadding: 22
    spacing: 22

    BackLink {
        anchors.left: parent.left
        onClicked: App.navigator.back()
    }

    AppText {
        width: header.width
        text: header.title
        font: Theme.viewTitle
        color: Theme.fg
        elide: Text.ElideRight
        Accessible.role: Accessible.Heading
    }
}
