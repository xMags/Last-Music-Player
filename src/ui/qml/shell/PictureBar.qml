pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The top of a page with a picture (PictureGround): Back on a round of glass, always there,
// and as the page's own buttons leave, a bar in the page's colour with its name, Play and the
// way back to the top.
Item {
    id: bar

    // Kept free at the bar's end, where the window's own buttons may stand.
    property real reservedEnd: 0

    readonly property PictureGround ground: PageHeadings.ground as PictureGround
    readonly property PageHeading heading: PageHeadings.current as PageHeading
    readonly property real arrival: heading?.arrival ?? 0
    // Only in the second half of its way, when the page's own buttons have gone.
    readonly property real detailsOpacity: Math.max(0, 2 * arrival - 1)

    // Where its buttons are in the window: the bar lies on the title strip, which drags
    // the window everywhere else.
    signal controlsMoved(var places)

    implicitHeight: 60
    visible: ground !== null

    function reportControls() {
        const shown = bar.visible ? [back, play, up].filter(button => button.visible) : []
        bar.controlsMoved(shown.map(button => button.mapToItem(null, 0, 0, button.width, button.height)))
    }

    onVisibleChanged: Qt.callLater(bar.reportControls)
    onWidthChanged: Qt.callLater(bar.reportControls)
    onReservedEndChanged: Qt.callLater(bar.reportControls)

    // Once it is there, what lies behind takes no clicks and no hover through the bar.
    HoverHandler {
        enabled: bar.arrival > 0
        blocking: true
    }

    MouseArea {
        anchors.fill: parent
        enabled: bar.arrival > 0
        acceptedButtons: Qt.AllButtons
    }

    Rectangle {
        anchors.fill: parent
        opacity: bar.arrival
        color: bar.ground?.look.ground ?? Theme.page

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: bar.ground?.look.line ?? Theme.divider
        }
    }

    component BarAction: PageAction {
        look: bar.ground?.look ?? Theme.pageLook("transparent", Theme.page, Theme.dark)
        onVisibleChanged: Qt.callLater(bar.reportControls)
        onXChanged: Qt.callLater(bar.reportControls)
    }

    BarAction {
        id: back

        x: Direction.place(22, width, bar.width)
        anchors.verticalCenter: parent.verticalCenter
        width: 36
        height: 36
        iconName: "chevron"
        iconSize: 20
        rotation: 180
        restColor: look.glass
        label: qsTr("Back")
        onClicked: bar.heading.backClicked()
    }

    AppText {
        readonly property real start: 22 + back.width + 12
        readonly property real end: bar.width - bar.endSpace - up.width - 12 - (play.visible ? play.width + 12 : 0)

        x: Direction.place(start, width, bar.width)
        width: Math.max(0, end - start)
        anchors.verticalCenter: parent.verticalCenter
        opacity: bar.detailsOpacity
        visible: opacity > 0
        text: bar.heading?.title ?? ""
        font.family: Theme.collectionTitle.family
        font.weight: Font.Bold
        font.pixelSize: 15
        color: bar.ground?.look.text ?? Theme.fg
        elide: Text.ElideRight
    }

    readonly property real endSpace: Math.max(Theme.contentGutter, reservedEnd + 14)

    PagePlay {
        id: play

        x: Direction.place(bar.width - bar.endSpace - up.width - 12 - width, width, bar.width)
        anchors.verticalCenter: parent.verticalCenter
        implicitHeight: 36
        minimumWidth: 140
        visible: opacity > 0
        opacity: (bar.heading?.canPlay ?? false) ? bar.detailsOpacity : 0
        look: bar.ground?.look ?? Theme.pageLook("transparent", Theme.page, Theme.dark)
        playing: bar.heading?.playing ?? false
        started: bar.heading?.started ?? false
        onVisibleChanged: Qt.callLater(bar.reportControls)
        onXChanged: Qt.callLater(bar.reportControls)
        onClicked: bar.heading.playClicked()
    }

    BarAction {
        id: up

        x: Direction.place(bar.width - width - bar.endSpace, width, bar.width)
        anchors.verticalCenter: parent.verticalCenter
        width: 34
        height: 34
        visible: opacity > 0
        opacity: bar.detailsOpacity
        iconName: "arrow-up"
        iconSize: 18
        label: qsTr("Back to top")
        onClicked: bar.heading.scrollToTop()
    }
}
