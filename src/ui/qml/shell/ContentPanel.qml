import QtQuick
import LastMusicPlayer

// The ground the pages lie on: one plain colour up to the window's top, with a
// hairline towards the sidebar. A page with a picture tints it.
Rectangle {
    readonly property PictureGround pictureGround: PageHeadings.ground as PictureGround

    color: pictureGround?.look.ground ?? Theme.page

    Behavior on color {
        enabled: PageHeadings.ground !== null && !Motion.reduced
        ColorAnimation { duration: Motion.coverShades; easing: Motion.ease }
    }

    Rectangle {
        anchors.left: parent.left
        // Over the picture of a page that has one.
        z: 1
        width: 1
        height: parent.height
        color: Theme.divider
    }
}
