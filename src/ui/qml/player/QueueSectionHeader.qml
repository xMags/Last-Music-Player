import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// The Up Next header (.queue-header, styles.css 1270-1276 and 1896-1914):
// "Up next" in the side panel, small capitals in the full-screen panel,
// "Autoplay off" in the accent colour while related songs will not top the
// queue up, and, while songs are queued, the red "Clear".
RowLayout {
    id: header

    property bool isFullscreen: false
    property color labelColor: Theme.fgTertiary
    property color statusColor: Theme.accentColor
    property color clearColor: Theme.queueClear
    property color clearHoverColor: Theme.queueClearHover

    spacing: 8

    // Each takes the free width, so the status and Clear sit at the end.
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

    AppText {
        visible: App.queueRail.autoplayStatus !== ""
        text: App.queueRail.autoplayStatus
        font: Theme.queueStatus
        color: header.statusColor
    }

    T.AbstractButton {
        id: clear

        visible: App.queueRail.queue.count > 0
        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        padding: 0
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
}
