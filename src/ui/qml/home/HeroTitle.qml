import QtQuick
import LastMusicPlayer

// The song's name on the "Jump back in" card, as large as `room` allows: a long one gets
// smaller before it is cut. The item is as high as the lines it shows.
Item {
    id: root

    required property real room
    property int largestSize: 34

    implicitHeight: name.contentHeight

    AppText {
        id: name

        width: parent.width
        height: Math.max(0, root.room)
        text: App.home.heroName
        font.family: Theme.heroTitle.family
        font.weight: Theme.heroTitle.weight
        font.letterSpacing: Theme.heroTitle.letterSpacing
        font.pixelSize: root.largestSize
        fontSizeMode: Text.Fit
        minimumPixelSize: 18
        lineHeight: 0.9
        color: Theme.fullscreenText
        wrapMode: Text.WordWrap
        elide: Text.ElideRight
        clip: contentWidth > width
    }
}
