import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A button of the dialog that adds an addon: a 40px pill, filled with the
// accent when `primary`, else only its words. While `busy` a spinner takes
// the place of the words, at the same width.
T.Button {
    id: control

    property bool primary: false
    property bool busy: false

    readonly property color ink: primary ? Theme.accentInk : Theme.fgSecondary

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: 40
    leftPadding: primary ? 20 : 18
    rightPadding: leftPadding
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    font: Theme.buttonLabel
    Accessible.name: busy ? qsTr("Checking…") : text

    HoverHandler {
        cursorShape: control.busy ? Qt.ArrowCursor : Qt.PointingHandCursor
    }

    contentItem: Item {
        implicitWidth: label.implicitWidth

        AppText {
            id: label

            anchors.centerIn: parent
            opacity: control.busy ? 0 : 1
            text: control.text
            font: control.font
            color: control.ink
            Accessible.ignored: true
        }

        SettingsSpinner {
            anchors.centerIn: parent
            visible: control.busy
            ringColor: Qt.alpha(control.ink, 0.3)
            color: control.ink
        }
    }

    background: ButtonSurface {
        radius: height / 2
        color: {
            if (control.primary)
                return control.hovered && !control.busy ? Theme.mixOklab(Theme.accentColor, Theme.fg, 0.88) : Theme.accentColor
            return control.hovered ? Theme.hover : "transparent"
        }
        rippleEnabled: !control.busy
        focusShown: control.visualFocus
    }
}
