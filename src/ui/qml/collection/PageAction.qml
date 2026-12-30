import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// A round button of a page with a picture (PictureHeader), in the page's own colours.
T.AbstractButton {
    id: control

    required property pageLook look
    required property string iconName
    // Its name for screen readers, and its tooltip.
    required property string label
    property real iconSize: 20
    property color restColor: look.button

    implicitWidth: 44
    implicitHeight: 44
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    scale: down && !Motion.reduced ? 0.95 : 1
    Accessible.name: control.label
    ToolTip.visible: control.hovered
    ToolTip.text: control.label
    ToolTip.delay: 500

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    Behavior on scale {
        NumberAnimation { duration: Motion.chipFade; easing: Motion.ease }
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: control.iconName
            size: control.iconSize
            color: control.look.text
        }
    }

    background: ButtonSurface {
        radius: height / 2
        color: control.hovered ? control.look.buttonHover : control.restColor
        focusShown: control.visualFocus
    }
}
