pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The bar over a scrolled page: Back once the page's own Back has left, then also the page's
// cover, title and Play once its header has. At its end, the way back to the top. The page's
// PageHeading says what and when.
Item {
    id: bar

    // What scrolls behind the bar.
    required property Item backdrop

    // Kept free at the bar's end, where the window's own buttons may stand.
    property real reservedEnd: 0

    readonly property PageHeading heading: PageHeadings.current as PageHeading
    readonly property int coverSide: 40
    // Narrower than this, the title needs the room of the info line.
    readonly property int infoMinimumWidth: 560

    // Where its buttons are in the window: the bar lies on the title strip, which drags
    // the window everywhere else.
    signal controlsMoved(var places)

    implicitHeight: Theme.titleBarHeight + Theme.pageBarHeight
    clip: true
    visible: opacity > 0
    opacity: 0

    function reportControls() {
        const shown = bar.visible ? [back, play, up].filter(button => button.visible) : []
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

        item: bar
    }

    Fade {
        id: detailsFade

        item: details
    }

    // What lies behind takes no clicks and no hover through the bar.
    HoverHandler { blocking: true }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
    }

    // The page's own colour, so what scrolls behind shows blurred only.
    Rectangle {
        anchors.fill: parent
        color: Theme.page
    }

    BackdropBlur {
        source: bar.backdrop
        blurPx: 24
        saturate: 1.5
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.alpha(Theme.page, 0.7)
    }

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Theme.stroke
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.contentGutter
        anchors.rightMargin: Math.max(Theme.contentGutter + Theme.contentScrollLane, bar.reservedEnd + spacing)
        spacing: 14

        RoundAction {
            id: back

            visible: bar.heading !== null && bar.heading.backLink !== null
            iconName: "chevron"
            iconRotation: 180
            toolTip: qsTr("Back")
            Accessible.name: qsTr("Back")
            onClicked: bar.heading.backClicked()
        }

        RowLayout {
            id: details

            Layout.fillWidth: true
            spacing: 14
            visible: opacity > 0
            opacity: 0

            Loader {
                Layout.preferredWidth: bar.coverSide
                Layout.preferredHeight: bar.coverSide
                visible: active
                active: bar.heading?.hasCover ?? false
                sourceComponent: cover
            }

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

            PlayPill {
                id: play

                onXChanged: Qt.callLater(bar.reportControls)
                onWidthChanged: Qt.callLater(bar.reportControls)
                onVisibleChanged: Qt.callLater(bar.reportControls)
                visible: bar.heading?.canPlay ?? false
                playing: bar.heading?.playing ?? false
                started: bar.heading?.started ?? false
                onClicked: bar.heading.playClicked()
            }
        }

        // Keeps Back at the start while it is alone.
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

    Component {
        id: cover

        CollectionCover {
            Binding on silk {
                when: bar.heading !== null
                value: bar.heading?.silk
            }
            coverStyle: bar.heading?.coverStyle ?? "image"
            source: bar.heading?.artworkUrl ?? ""
            artworkId: bar.heading?.artworkId ?? ""
            collage: bar.heading?.collage ?? []
            radius: bar.heading?.roundCover ? bar.coverSide / 2 : Theme.radiusMd
        }
    }
}
