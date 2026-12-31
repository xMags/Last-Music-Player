import QtQuick
import LastMusicPlayer

// Back, at the start of a page's bar (PageBar, PictureBar): in the same place on every page.
PageAction {
    // From the bar's start; its round ends a little before the page's text begins.
    readonly property int margin: 22

    implicitWidth: 36
    implicitHeight: 36
    iconName: "chevron"
    iconSize: 20
    rotation: 180
    label: qsTr("Back")
}
