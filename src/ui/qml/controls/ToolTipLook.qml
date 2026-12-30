pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// Gives the window's tooltips the app's own look. Every `ToolTip.text` in the app is
// shown by one shared popup; placed once in the window, this dresses that popup as a
// small raised bubble that follows the theme.
Item {
    id: look

    readonly property T.ToolTip shared: look.ToolTip.toolTip
    readonly property int longestLine: 320
    readonly property int gap: 6

    Component.onCompleted: {
        shared.popupType = T.Popup.Item
        shared.background = bubble
        // The popup takes in only a content item that has no parent.
        label.parent = null
        shared.contentItem = label
        shared.enter = fadeIn
        shared.exit = fadeOut
        shared.margins = 8
        shared.verticalPadding = 6
        shared.horizontalPadding = 10
        bubble.visible = true
        label.visible = true
        shared.y = Qt.binding(() => -shared.implicitHeight - look.gap)
    }

    // Both parts stay hidden until the popup has taken them.
    Item {
        id: bubble

        visible: false

        BoxShadow {
            anchors.fill: parent
            layers: Theme.shadowFlyout
            radius: Theme.radiusSm
        }

        Rectangle {
            anchors.fill: parent
            radius: Theme.radiusSm
            color: Theme.surface
            border.width: 1
            border.color: Theme.mixSrgb(Theme.fg, "transparent", 0.10)
        }
    }

    Item {
        id: label

        visible: false
        implicitWidth: words.width
        implicitHeight: words.implicitHeight

        AppText {
            id: words

            width: Math.min(Math.ceil(implicitWidth), look.longestLine)
            text: look.shared.text
            wrapMode: Text.Wrap
            font.family: Theme.body.family
            font.pixelSize: 13
            color: Theme.fg
        }
    }

    Transition {
        id: fadeIn

        enabled: !Motion.reduced
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Motion.chipFade; easing: Motion.ease }
    }

    Transition {
        id: fadeOut

        enabled: !Motion.reduced
        NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Motion.chipFade; easing: Motion.ease }
    }
}
