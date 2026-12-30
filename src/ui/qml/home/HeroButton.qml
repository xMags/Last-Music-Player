import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// The hero card's buttons, 40px high unless set otherwise, on its silk:
// - Play: a white pill with dark ink, or a circle when `round`; 97% while pressed.
// - Radio: a pill of faint white.
// - More: a circle of the same.
T.Button {
    id: control

    enum Kind { Play, Radio, More }

    property int kind: HeroButton.Play
    property string iconName: ""
    // The reference's title attribute.
    property string toolTip: ""

    property bool round: kind === HeroButton.More
    readonly property bool play: kind === HeroButton.Play

    implicitHeight: 40
    implicitWidth: round ? implicitHeight : implicitContentWidth + leftPadding + rightPadding
    readonly property real startPadding: round ? 0 : play ? 16 : 14
    readonly property real endPadding: round ? 0 : play ? 20 : 18
    leftPadding: Direction.mirrored ? endPadding : startPadding
    rightPadding: Direction.mirrored ? startPadding : endPadding
    spacing: 8
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    font: play ? Theme.collectionPlay : Theme.quickTitle
    scale: play && down && !Motion.reduced ? 0.97 : 1

    ToolTip.visible: toolTip !== "" && hovered
    ToolTip.text: toolTip
    ToolTip.delay: 500

    Behavior on scale {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.controlFade; easing: Motion.standard }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Item {
        implicitWidth: control.round ? control.implicitHeight : row.implicitWidth
        implicitHeight: 40

        Row {
            id: row

            anchors.centerIn: parent
            spacing: control.spacing

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: control.iconName
                size: !control.play ? 18 : control.round ? 20 : 16
                color: label.color
            }

            AppText {
                id: label

                anchors.verticalCenter: parent.verticalCenter
                visible: !control.round
                text: control.text
                font: control.font
                color: control.play ? Theme.fullscreenPlayGlyph : Theme.fullscreenText
            }
        }
    }

    background: ButtonSurface {
        radius: height / 2
        color: control.play ? Qt.rgba(1, 1, 1, control.hovered ? 1 : 0.94)
                            : Qt.rgba(1, 1, 1, control.hovered ? 0.28 : 0.18)
        fadeDuration: Motion.controlFade
        focusShown: control.visualFocus
    }
}
