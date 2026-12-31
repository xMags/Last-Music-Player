import QtQuick
import LastMusicPlayer

// In place of the found albums when they did not come, with a way to ask again.
Row {
    spacing: 12

    AppText {
        anchors.verticalCenter: parent.verticalCenter
        text: qsTr("Albums aren't loading right now.")
        font: Theme.body
        color: Theme.fgSecondary
    }

    AppButton {
        text: qsTr("Try again")
        onClicked: App.search.retryAlbums()
    }
}
