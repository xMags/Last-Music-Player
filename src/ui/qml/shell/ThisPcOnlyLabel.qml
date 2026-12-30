import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// Says in the sidebar that only the music on this PC plays, and turns that off.
// In the narrow sidebar it is an icon that leads to the switch in Settings.
Item {
    id: label

    property bool collapsed: false

    implicitHeight: 42

    Rectangle {
        anchors.fill: parent
        radius: 8
        color: Theme.accentSoft
        border.width: Theme.highContrast ? 1 : 0
        border.color: Theme.stroke
        visible: !label.collapsed

        Icon {
            id: glyph

            x: Direction.place(12, width, parent.width)
            anchors.verticalCenter: parent.verticalCenter
            name: "laptop"
            size: 18
            color: Theme.fg
        }

        AppText {
            x: Direction.place(12 + 18 + 10, width, parent.width)
            width: parent.width - (12 + 18 + 10) - turnOff.width - 2 * 4
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("This PC only")
            font: Theme.navLabelActive
            color: Theme.fg
            horizontalAlignment: Text.AlignLeft
            elide: Text.ElideRight
        }

        T.AbstractButton {
            id: turnOff

            x: Direction.place(parent.width - width - 4, width, parent.width)
            anchors.verticalCenter: parent.verticalCenter
            implicitWidth: turnOffText.implicitWidth + 2 * 10
            implicitHeight: 34
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Turn off This PC only")
            onClicked: App.source.setOnlyThisPc(false)

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }

            contentItem: AppText {
                id: turnOffText

                text: qsTr("Turn off")
                font: Theme.navLabelActive
                color: Theme.accentColor
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }

            background: Rectangle {
                radius: 6
                color: turnOff.hovered ? Theme.accentSoft2 : "transparent"

                FocusRing {
                    shown: turnOff.visualFocus
                    controlRadius: 6
                }
            }
        }
    }

    T.AbstractButton {
        id: mark

        anchors.fill: parent
        visible: label.collapsed
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("This PC only")
        ToolTip.visible: hovered
        ToolTip.text: Accessible.name
        ToolTip.delay: 500
        onClicked: App.navigator.openSettings("playback")

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }

        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                name: "laptop"
                size: 20
                color: Theme.accentColor
            }
        }

        background: Rectangle {
            radius: 8
            color: mark.hovered ? Theme.accentSoft2 : Theme.accentSoft

            FocusRing {
                shown: mark.visualFocus
                controlRadius: 8
            }
        }
    }
}
