import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// One row of the sidebar (.nav-item, styles.css 302-336): an icon and a
// label, 38px high. The active row is tinted with the accent and shows its
// filled icon. In the collapsed (icon-only) sidebar the label hides and the
// name shows as a tooltip instead.
T.AbstractButton {
    id: control

    property bool active: false
    property bool collapsed: false
    // The icon on the left; any item can replace it (playlist swatches).
    property Component leading: null
    property int gap: 18
    // A page of the row above it starts further in.
    property int indent: 0
    // Its menu is open, which says more than its name.
    property bool menuOpen: false
    // Kept free at the row's end, for buttons of its own.
    property int trailingSpace: 0
    // .nav-count: a small accent pill at the row's end ("3" songs on their
    // way); hidden at 0 and in the collapsed sidebar.
    property int count: 0
    property string countLabel: ""
    // A right click or the Menu key asks for its menu.
    property bool hasMenu: false

    signal menuRequested(point at, bool fromKeyboard)

    readonly property int startPadding: collapsed ? 0 : 12 + indent
    readonly property int endPadding: collapsed ? 0 : 12 + trailingSpace

    implicitHeight: collapsed ? 42 : 38
    leftPadding: Direction.mirrored ? endPadding : startPadding
    rightPadding: Direction.mirrored ? startPadding : endPadding
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus

    ToolTip.visible: !menuOpen && collapsed && hovered
    ToolTip.text: text
    ToolTip.delay: 500

    Keys.onMenuPressed: {
        if (control.hasMenu)
            control.menuRequested(Qt.point(width / 2, height / 2), true)
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        enabled: control.hasMenu
        onTapped: eventPoint => control.menuRequested(eventPoint.position, false)
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Item {
        Row {
            // Placed, not anchored: an anchor set to undefined leaves the row
            // where the centring put it, so rows laid out while the sidebar
            // was collapsed kept an offset.
            x: control.collapsed ? (parent.width - width) / 2 : Direction.place(0, width, parent.width)
            anchors.verticalCenter: parent.verticalCenter
            spacing: control.collapsed ? 0 : control.gap

            Loader {
                id: leadingSlot

                anchors.verticalCenter: parent.verticalCenter
                sourceComponent: control.leading
            }

            AppText {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, control.availableWidth - leadingSlot.width - control.gap
                                - (countPill.visible ? countPill.width + 8 : 0))
                visible: !control.collapsed
                text: control.text
                font: control.active ? Theme.navLabelActive : Theme.navLabel
                color: control.active ? Theme.accentColor : Theme.fg
                elide: Text.ElideRight
            }
        }
    }

    // min-width 20px, 20px high, padded 0 6px, 12px 600 in the accent on
    // the stronger accent tint, fully round.
    Rectangle {
        id: countPill

        parent: control.contentItem
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        visible: control.count > 0 && !control.collapsed
        width: Math.max(20, countText.implicitWidth + 2 * 6)
        height: 20
        radius: 10
        color: Theme.accentSoft2
        Accessible.name: control.countLabel

        AppText {
            id: countText

            anchors.centerIn: parent
            text: control.count
            font: Theme.navCount
            color: Theme.accentColor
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
