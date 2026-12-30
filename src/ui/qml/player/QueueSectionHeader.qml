import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// The heading above the listener's own songs in the queue: "Up next" in the side panel,
// small capitals in the full-screen panel, then "Clear" and the autoplay button. It folds
// away when only autoplay's songs are left, which have a heading of their own.
Item {
    id: header

    property bool isFullscreen: false
    property real gapAbove: 0
    property real gapBelow: 0
    property color labelColor: Theme.fgTertiary
    property color clearColor: Theme.queueClear
    property color clearHoverColor: Theme.queueClearHover

    readonly property bool isShown: App.queueRail.showsUpNext
    readonly property real fullHeight: gapAbove + row.implicitHeight + gapBelow

    implicitWidth: row.implicitWidth
    implicitHeight: isShown ? fullHeight : 0
    opacity: isShown ? 1 : 0
    enabled: isShown
    clip: height < fullHeight

    Behavior on implicitHeight {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.listGlide; easing: Motion.water }
    }
    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.listLeave; easing: Motion.ease }
    }

    RowLayout {
        id: row

        y: header.gapAbove
        width: header.width
        spacing: 12

        // Each takes the free width, so the buttons sit at the end.
        PanelHeading {
            Layout.fillWidth: true
            visible: !header.isFullscreen
            text: qsTr("Up next")
        }

        RailSectionLabel {
            Layout.fillWidth: true
            Layout.maximumWidth: Number.POSITIVE_INFINITY
            visible: header.isFullscreen
            text: qsTr("NEXT IN QUEUE")
            rule: false
            textColor: header.labelColor
        }

        T.AbstractButton {
            id: clear

            visible: App.queueRail.ownCount > 0
            implicitWidth: implicitContentWidth
            implicitHeight: implicitContentHeight
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            Accessible.name: qsTr("Clear the queue")
            // Clears at once, as the reference does (only its phone sheet asks).
            onClicked: App.queueRail.clearUpcoming()

            contentItem: AppText {
                id: clearLabel

                text: qsTr("Clear")
                font: header.isFullscreen ? Theme.queueAction : Theme.trackArtist
                color: clear.hovered ? header.clearHoverColor : header.clearColor

                // :hover underlines it, 3px below the text.
                Rectangle {
                    y: clearLabel.baselineOffset + 3
                    width: clearLabel.width
                    height: 1
                    visible: clear.hovered
                    color: clearLabel.color
                }
            }

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }

            FocusRing {
                shown: clear.visualFocus
                controlRadius: 2
            }
        }

        AutoplayButton {
            onDark: header.isFullscreen
        }
    }
}
