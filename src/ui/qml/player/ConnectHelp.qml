pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// "Don't see your device?" at the foot of the Connect panel; it unfolds to what each kind
// of device needs.
Column {
    id: help

    required property real sidePadding
    property bool isOpen: false

    readonly property real rowWidth: width - 2 * sidePadding

    bottomPadding: 8

    Rectangle {
        width: help.width
        height: 1
        color: Theme.divider
    }

    Item { width: 1; height: 8 }

    T.AbstractButton {
        id: question

        x: help.sidePadding
        width: help.rowWidth
        implicitHeight: 44
        leftPadding: 8
        rightPadding: 8
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.name: label.text
        onClicked: help.isOpen = !help.isOpen

        HoverHandler { cursorShape: Qt.PointingHandCursor }

        contentItem: Item {
            AppText {
                id: label

                anchors.left: parent.left
                anchors.right: arrow.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Don't see your device?")
                font: Theme.connectRowName
                color: Theme.fg
                elide: Text.ElideRight
            }

            Icon {
                id: arrow

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                name: "chevron"
                size: 16
                color: Theme.fgSecondary
                rotation: help.isOpen ? 90 : -90

                Behavior on rotation {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: Motion.hoverLift; easing: Motion.ease }
                }
            }
        }

        background: ButtonSurface {
            radius: Theme.radiusMd
            color: question.hovered ? Theme.hover : Qt.alpha(Theme.hover, 0)
            focusShown: question.visualFocus
            focusOffset: -2
        }
    }

    Item {
        x: help.sidePadding
        width: help.rowWidth
        height: help.isOpen ? answers.implicitHeight : 0
        opacity: help.isOpen ? 1 : 0
        visible: height > 0
        clip: true

        Behavior on height {
            enabled: !Motion.reduced
            NumberAnimation { duration: Motion.segmentGlide; easing: Motion.segment }
        }
        Behavior on opacity {
            enabled: !Motion.reduced
            NumberAnimation { duration: Motion.hoverLift; easing: Motion.ease }
        }

        Column {
            id: answers

            width: parent.width

            Answer {
                iconName: "phone"
                kind: qsTr("Computers and phones")
                need: qsTr("Open Last Music with the same account")
            }

            Answer {
                iconName: "speaker"
                kind: qsTr("TVs and speakers")
                need: qsTr("Use the same Wi-Fi as this PC")
            }
        }
    }

    component Answer: Item {
        id: answer

        required property string iconName
        required property string kind
        required property string need

        width: help.rowWidth
        implicitHeight: 52

        Icon {
            // In the middle of the tiles above.
            x: Direction.place(8 + 12, width, answer.width)
            anchors.verticalCenter: parent.verticalCenter
            name: answer.iconName
            size: 20
            color: Theme.fgSecondary
        }

        Column {
            x: Direction.place(8 + 44 + 12, width, answer.width)
            width: answer.width - (8 + 44 + 12) - 8
            anchors.verticalCenter: parent.verticalCenter
            spacing: 1

            AppText {
                width: parent.width
                text: answer.kind
                font: Theme.connectRowName
                color: Theme.fg
                elide: Text.ElideRight
            }

            AppText {
                width: parent.width
                text: answer.need
                font: Theme.connectDetail
                color: Theme.fgSecondary
                elide: Text.ElideRight
            }
        }
    }
}
