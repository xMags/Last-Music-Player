pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// A sidebar row that opens its pages below it, and folds them away again. While folded it is
// lit for the page inside that is open, and carries the count of what is inside.
Column {
    id: fold

    property string title: ""
    property string iconName: ""
    // The filled form of the icon, for a lit row; empty for an icon without one.
    property string activeIconName: iconName
    property bool open: true
    // The open page is one of those inside.
    property bool holdsActive: false
    property int count: 0
    property string countLabel: ""
    // The name of what "+" adds; empty for no "+".
    property string addLabel: ""
    // The sidebar shows icons only: no row, the pages always there.
    property bool collapsed: false
    default property alias pages: inside.data

    readonly property bool lit: holdsActive && !open

    // From 0, folded, to 1.
    property real shown: open || collapsed ? 1 : 0

    signal toggled()
    signal addRequested()

    Behavior on shown {
        enabled: !Motion.reduced
        NumberAnimation { duration: 220; easing: Motion.water }
    }

    NavItem {
        id: row

        width: fold.width
        visible: !fold.collapsed
        text: fold.title
        active: fold.lit
        trailingSpace: fold.addLabel !== "" ? 58 : 32
        count: fold.open ? 0 : fold.count
        countLabel: fold.countLabel
        Accessible.checkable: true
        Accessible.checked: fold.open
        leading: Icon {
            name: fold.lit ? fold.activeIconName : fold.iconName
            size: 22
            color: fold.lit ? Theme.accentColor : Theme.fg
        }
        onClicked: fold.toggled()

        Icon {
            x: Direction.place(row.width - width - 13, width, row.width)
            anchors.verticalCenter: parent.verticalCenter
            name: "chevron"
            size: 16
            // Down while open, along the reading direction while folded.
            rotation: Direction.mirrored ? 180 - 90 * fold.shown : 90 * fold.shown
            color: Theme.fgTertiary
        }

        IconButton {
            id: add

            x: Direction.place(row.width - width - 38, width, row.width)
            anchors.verticalCenter: parent.verticalCenter
            visible: fold.addLabel !== ""
            implicitWidth: 28
            iconName: "plus"
            Accessible.name: fold.addLabel
            ToolTip.visible: add.hovered
            ToolTip.text: fold.addLabel
            ToolTip.delay: 500
            onClicked: fold.addRequested()
        }
    }

    Item {
        width: fold.width
        height: inside.implicitHeight * fold.shown
        visible: fold.shown > 0
        // Whole again once open: a clip would cut the rows' focus rings.
        clip: fold.shown < 1

        Column {
            id: inside

            width: parent.width
            topPadding: fold.collapsed ? 0 : 2
            spacing: 2
        }
    }
}
