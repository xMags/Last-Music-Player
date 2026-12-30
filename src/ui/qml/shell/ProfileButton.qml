pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// The card at the foot of the sidebar that opens Settings: a 40px avatar (the
// picture when there is one, else a listener), the name and the plan label,
// and a gear, in the shape of the rows above it. Collapsed, the gear sits on
// the avatar's corner. `active` while Settings is open.
T.AbstractButton {
    id: control

    property string name
    property string plan
    // Already checked against the account address rules; empty for none.
    property url avatarUrl
    property bool collapsed: false
    property bool active: false

    readonly property string gearName: active ? "nav-settings-active" : "nav-settings"

    padding: 8
    leftPadding: collapsed ? 0 : Direction.mirrored ? 12 : 8
    rightPadding: collapsed ? 0 : Direction.mirrored ? 8 : 12
    implicitHeight: 40 + topPadding + bottomPadding
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: qsTr("Settings")
    Accessible.description: [name, plan].filter(text => text !== "" && text !== Accessible.name).join(", ")

    ToolTip.visible: collapsed && hovered
    ToolTip.text: qsTr("Settings")
    ToolTip.delay: 500

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Item {
        Row {
            anchors.verticalCenter: parent.verticalCenter
            x: control.collapsed ? (parent.width - width) / 2 : Direction.place(0, width, parent.width)
            spacing: 12

            ArtTile {
                width: 40
                height: 40
                radius: 20
                source: control.avatarUrl
                artworkId: control.name
                standIn: Theme.listenerPicture

                Rectangle {
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: -4
                    visible: control.collapsed
                    width: 20
                    height: 20
                    radius: 10
                    color: Theme.surface

                    Icon {
                        anchors.centerIn: parent
                        name: control.gearName
                        size: 14
                        color: control.active ? Theme.accentColor : Theme.fg
                    }
                }
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                visible: !control.collapsed
                width: Math.max(0, control.availableWidth - 40 - 12 - gear.width - 12)

                AppText {
                    width: parent.width
                    text: control.name
                    font: Theme.profileName
                    color: control.active ? Theme.accentColor : Theme.fg
                    elide: Text.ElideRight
                }

                AppText {
                    anchors.left: parent.left
                    topPadding: 2
                    visible: control.plan !== ""
                    text: control.plan
                    font: Theme.profileTier
                    color: Theme.accentColor
                }
            }
        }

        Icon {
            id: gear

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: !control.collapsed
            name: control.gearName
            size: 22
            color: control.active ? Theme.accentColor : Theme.fg
        }
    }

    background: Rectangle {
        radius: Theme.radiusMd
        color: control.active ? Theme.accentSoft : control.hovered ? Theme.hover : "transparent"

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.navItemFade; easing: Motion.ease }
        }

        PressRipple {
            radius: parent.radius
            surfaceColor: Theme.bg
        }

        FocusRing {
            shown: control.visualFocus
            controlRadius: parent.radius
            offset: -2
        }
    }
}
