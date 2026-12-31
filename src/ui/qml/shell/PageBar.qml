pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The top of a page without a picture: Back, always there on a page behind another, and once
// the page scrolls a bar of glass under it, with the page's title when its header has left.
// At its end, Play and the way back to the top. The page's PageHeading says what and when.
Item {
    id: bar

    // What scrolls behind the bar.
    required property Item backdrop

    // Kept free at the bar's end, where the window's own buttons may stand.
    property real reservedEnd: 0

    readonly property PageHeading heading: PageHeadings.current as PageHeading
    // Narrower than this, the title needs the room of the info line.
    readonly property int infoMinimumWidth: 560
    // Narrower than this, the page's own controls leave the room to the title and Play.
    readonly property int toolsMinimumWidth: 720
    // How far the bar has come, from 0 to 1.
    readonly property alias arrival: sheet.opacity
    readonly property bool backStays: heading?.hasBack ?? false

    // Where its buttons are in the window: the bar lies on the title strip, which drags
    // the window everywhere else.
    signal controlsMoved(var places)

    implicitHeight: Theme.titleBarHeight + Theme.pageBarHeight
    clip: true
    // A page with a picture has a bar of its own (PictureBar).
    visible: (backStays || arrival > 0) && PageHeadings.ground === null

    function reportControls() {
        const shown = bar.visible ? [back, tools, play, up].filter(button => button.visible) : []
        bar.controlsMoved(shown.map(button => button.mapToItem(null, 0, 0, button.width, button.height)))
    }

    onVisibleChanged: Qt.callLater(bar.reportControls)
    onWidthChanged: Qt.callLater(bar.reportControls)

    // With another page the bar is there or gone at once: it never fades under a title that
    // is not the one it came with.
    onHeadingChanged: {
        barFade.show(bar.heading !== null && bar.heading.barNeeded, false)
        detailsFade.show(bar.heading !== null && bar.heading.passed, false)
    }

    Connections {
        target: bar.heading

        function onBarNeededChanged() {
            barFade.show(bar.heading.barNeeded, true)
        }

        function onPassedChanged() {
            detailsFade.show(bar.heading.passed, true)
        }
    }

    component Fade: NumberAnimation {
        id: fade

        required property Item item

        function show(shown: bool, animated: bool) {
            fade.stop()
            if (!animated || Motion.reduced) {
                fade.item.opacity = shown ? 1 : 0
                return
            }

            fade.to = shown ? 1 : 0
            fade.start()
        }

        target: fade.item
        property: "opacity"
        duration: Motion.controlFade
        easing: Motion.ease
    }

    Fade {
        id: barFade

        item: sheet
    }

    Fade {
        id: detailsFade

        item: details
    }

    BackButton {
        id: back

        z: 1
        x: Direction.place(margin, width, bar.width)
        anchors.verticalCenter: parent.verticalCenter
        look: Theme.pageLook("transparent", Theme.page, Theme.dark)
        visible: opacity > 0
        opacity: bar.backStays ? 1 : (bar.heading?.backLink ?? null) !== null ? bar.arrival : 0
        onVisibleChanged: Qt.callLater(bar.reportControls)
        onXChanged: Qt.callLater(bar.reportControls)
        onClicked: bar.heading.backClicked()
    }

    Item {
        id: sheet

        anchors.fill: parent
        visible: opacity > 0
        opacity: 0
        onVisibleChanged: Qt.callLater(bar.reportControls)

        // What lies behind takes no clicks and no hover through the bar.
        HoverHandler { blocking: true }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
        }

        BarGlass {
            backdrop: bar.backdrop
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: back.visible ? back.margin + back.width + 12 : Theme.contentGutter
            anchors.rightMargin: Math.max(Theme.contentGutter + Theme.contentScrollLane, bar.reservedEnd + spacing)
            spacing: 14

            RowLayout {
                id: details

                Layout.fillWidth: true
                spacing: 14
                visible: opacity > 0
                opacity: 0

                AppText {
                    Layout.fillWidth: true
                    text: bar.heading?.title ?? ""
                    font: Theme.stateTitle
                    color: Theme.fg
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                AppText {
                    visible: text !== "" && bar.width >= bar.infoMinimumWidth
                    text: Direction.parts(bar.heading?.info ?? "")
                    font: Theme.collectionInfo
                    color: Theme.fgSecondary
                }

                Loader {
                    id: tools

                    onXChanged: Qt.callLater(bar.reportControls)
                    onWidthChanged: Qt.callLater(bar.reportControls)
                    onVisibleChanged: Qt.callLater(bar.reportControls)
                    visible: sourceComponent !== null && bar.width - bar.reservedEnd >= bar.toolsMinimumWidth
                    sourceComponent: bar.heading?.tools ?? null
                }

                PagePlay {
                    id: play

                    implicitHeight: 36
                    minimumWidth: 140
                    look: Theme.pageLook("transparent", Theme.page, Theme.dark)

                    onXChanged: Qt.callLater(bar.reportControls)
                    onWidthChanged: Qt.callLater(bar.reportControls)
                    onVisibleChanged: Qt.callLater(bar.reportControls)
                    visible: bar.heading?.canPlay ?? false
                    playing: bar.heading?.playing ?? false
                    started: bar.heading?.started ?? false
                    onClicked: bar.heading.playClicked()
                }
            }

            // Keeps the way up at the end while the title is not there.
            Item {
                Layout.fillWidth: true
                visible: !details.visible
            }

            RoundAction {
                id: up

                onXChanged: Qt.callLater(bar.reportControls)
                iconName: "arrow-up"
                toolTip: qsTr("Back to top")
                Accessible.name: qsTr("Back to top")
                onClicked: bar.heading.scrollToTop()
            }
        }
    }
}
