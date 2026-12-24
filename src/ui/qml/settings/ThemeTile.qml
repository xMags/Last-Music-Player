import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// One theme choice, 128px tall with 6px corners: a 72px sketch of the
// window in that theme (a sidebar, two grey lines and one in the accent;
// light, dark, or split down the middle for System), 12px in from the
// edges, over its 13px label, centred 12px below. Selected, the tile takes
// an accent tint and a 2px accent border. `mode` is "light", "dark" or
// "system".
T.AbstractButton {
    id: tile

    required property string mode
    property bool selected: false

    implicitWidth: 140
    implicitHeight: 128
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.RadioButton
    Accessible.checked: tile.selected

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    // The sketch of the window in one theme.
    component WindowSketch: Rectangle {
        id: sketch

        property bool dark: false

        radius: 4
        color: dark ? "#202020" : "#F3F3F3"
        border.width: 1
        border.color: dark ? "#3A3A3A" : "#D6D6D6"

        Rectangle {
            anchors.left: parent.left
            anchors.leftMargin: 6
            y: 6
            width: 22
            height: sketch.height - 12
            radius: 2
            color: sketch.dark ? "#2B2B2B" : "#E5E5E5"
        }

        Repeater {
            model: [
                { y: 10, share: 1.0 },
                { y: 22, share: 0.7 },
                { y: 34, share: 0.45 }
            ]

            Rectangle {
                required property int index
                required property var modelData

                anchors.left: parent.left
                anchors.leftMargin: 34
                y: modelData.y
                width: (sketch.width - 46) * modelData.share
                height: 6
                radius: 3
                color: index === 2 ? Theme.accentColor : (sketch.dark ? "#5A5A5A" : "#C8C8C8")
            }
        }
    }

    background: Rectangle {
        radius: 6
        color: tile.selected ? Qt.alpha(Theme.accentColor, Theme.dark ? 0.16 : 0.1)
            : tile.hovered ? Theme.mixSrgb(Theme.fg, Theme.surface, 0.035)
            : SettingsStyle.card
        border.width: tile.selected ? 2 : 1
        border.color: tile.selected ? Theme.accentColor : SettingsStyle.quiet

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.chipFade; easing: Motion.ease }
        }

        Behavior on border.color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.chipFade; easing: Motion.ease }
        }

        FocusRing {
            shown: tile.visualFocus
            controlRadius: 6
        }
    }

    contentItem: Item {
        WindowSketch {
            id: preview

            x: 12
            y: 12
            width: parent.width - 24
            height: 72
            dark: tile.mode === "dark"

            // System: the right half is the dark sketch, cut straight down
            // the middle.
            Item {
                visible: tile.mode === "system"
                x: Direction.place(preview.width / 2, width, preview.width)
                width: preview.width / 2
                height: preview.height
                clip: true

                WindowSketch {
                    x: -parent.x
                    width: preview.width
                    height: preview.height
                    dark: true
                }
            }
        }

        AppText {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 12 + 72 + 12
            text: tile.text
            font.family: SettingsStyle.family
            font.pixelSize: 13
            color: SettingsStyle.title
        }
    }
}
