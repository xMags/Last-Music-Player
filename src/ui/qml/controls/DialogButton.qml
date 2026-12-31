import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A button of a dialog: a 40px pill. The main answer is filled, with red when
// it deletes something; Quiet is only its words. While `busy` a spinner takes
// the place of the words, at the same width.
T.Button {
    id: control

    enum Kind { Quiet, Neutral, Primary, Danger }

    property int kind: DialogButton.Quiet
    property bool busy: false
    // What a screen reader says meanwhile.
    property string busyText: ""

    readonly property bool lit: hovered && enabled && !busy
    readonly property color ink: {
        switch (kind) {
        case DialogButton.Primary: return Theme.accentInk
        case DialogButton.Danger: return Theme.dangerConfirmInk
        case DialogButton.Neutral: return Theme.fg
        default: return Theme.fgSecondary
        }
    }
    readonly property color fill: {
        switch (kind) {
        case DialogButton.Primary: return lit ? Theme.mixOklab(Theme.accentColor, Theme.fg, 0.88) : Theme.accentColor
        case DialogButton.Danger: return lit ? Theme.dangerConfirmHover : Theme.danger
        case DialogButton.Neutral: return lit ? Theme.mixSrgb(Theme.neutral, Theme.fg, 0.94) : Theme.neutral
        default: return lit ? Theme.hover : "transparent"
        }
    }

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: 40
    leftPadding: kind === DialogButton.Quiet ? 18 : 20
    rightPadding: leftPadding
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    font: Theme.buttonLabel
    Accessible.name: busy && busyText !== "" ? busyText : text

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
        color: control.fill
        rippleEnabled: !control.busy
        focusShown: control.visualFocus
    }
}
