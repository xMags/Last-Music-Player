import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// What the quality badge opens: the lossless mark, the playing song's quality
// and format ("24-bit 96 kHz FLAC"), and a button to the Audio Quality card
// of Settings.
T.Popup {
    id: popover

    required property string quality
    // The format's parts, separated by " · ".
    required property string format

    // Open and not on its way out: `visible` lasts until it has faded away.
    property bool showing: false

    signal settingsRequested()

    width: 232
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    topPadding: 17
    leftPadding: 13
    rightPadding: 13
    bottomPadding: 13
    margins: 8
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent

    onAboutToShow: showing = true
    onAboutToHide: showing = false

    exit: PopupExit {}
    enter: Transition {
        enabled: !Motion.reduced
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Motion.menuDuration; easing: Motion.menu }
    }

    background: Rectangle {
        radius: Theme.radiusLg
        color: Theme.surface
        border.color: Theme.strokeStrong

        BoxShadow {
            anchors.fill: parent
            z: -1
            radius: Theme.radiusLg
            layers: Theme.shadowFlyout
        }
    }

    contentItem: Column {
        // The mark is shorter than its square icon, so the icon is centred
        // on a row of the mark's own height.
        Item {
            width: parent.width
            height: 31

            Icon {
                anchors.centerIn: parent
                name: "lossless"
                size: 48
                color: Theme.fgTertiary
            }
        }

        AppText {
            width: parent.width
            topPadding: 6
            text: popover.quality
            font.family: Theme.fontText
            font.pixelSize: 14
            font.weight: Font.DemiBold
            lineHeight: 20
            lineHeightMode: Text.FixedHeight
            horizontalAlignment: Text.AlignHCenter
            color: Theme.fg
        }

        AppText {
            width: parent.width
            bottomPadding: 12
            text: popover.format.split(" · ").join(" ")
            font.family: Theme.fontText
            font.pixelSize: 13
            lineHeight: 18
            lineHeightMode: Text.FixedHeight
            horizontalAlignment: Text.AlignHCenter
            color: Theme.fgSecondary
        }

        T.Button {
            id: settingsButton

            objectName: "openAudioQuality"
            width: parent.width
            height: 32
            text: qsTr("Audio Quality Settings")
            focus: true
            focusPolicy: Qt.StrongFocus
            hoverEnabled: true
            onClicked: {
                popover.close()
                popover.settingsRequested()
            }

            HoverHandler { cursorShape: Qt.PointingHandCursor }

            contentItem: AppText {
                text: settingsButton.text
                font.family: Theme.fontText
                font.pixelSize: 13
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                color: Theme.fg
            }

            background: Rectangle {
                radius: Theme.radiusSm
                color: settingsButton.hovered ? Theme.hover : "transparent"

                ColorFade on color {}
                border.color: Theme.strokeStrong

                FocusRing {
                    shown: settingsButton.visualFocus
                    controlRadius: Theme.radiusSm
                }
            }
        }
    }
}
