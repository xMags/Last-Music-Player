pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// One Up Next row (.queue-item, styles.css 1278-1330 and 1960-1975): the
// 44px cover, title and artist, the length and the "..." menu button, padded
// 6px 8px on a surface with the 8px radius that lights while pointed at. A
// lifted row (carried by the pointer) rises with the flyout shadow, and the
// row the lifted one would land before or after shows a 2px accent line on
// that side. Carried rows settle back over Motion.queueRowSettle.
//
// A row swiped left follows the pointer sideways over a red strip with a bin
// that fills in once letting go would remove it; let go short of that it
// slides back, and a removed row (`dismissing`) slides the rest of the way
// out while the list takes it away.
//
// The row only reports input; the list decides what it means.
Item {
    id: row

    required property int index
    required property string rowKey
    required property string title
    required property string artistLine
    required property url artworkUrl
    required property string artworkId
    required property string durationText
    required property string remoteUrl

    property bool lifted: false
    // -1: the lifted row lands before this one, 1: after it, 0: neither.
    property int dropEdge: 0
    // How far the row is carried from its place.
    property real carried: 0
    // Swiped left: how far (0 or negative), and whether a release removes it.
    property bool swiping: false
    property real swipe: 0
    property bool swipeArmed: false
    // Removed by a swipe: slides out. Undone after a while if the row stays
    // (the removal did not happen), so it can never be left off to the side.
    property bool dismissing: false
    // How far a heading above the row pushes it down.
    property real headingShift: 0
    // In the full-screen player.
    property bool onDark: false
    property color titleColor: Theme.fg
    property color subColor: Theme.fgTertiary
    property color hoverColor: Theme.hover

    // Left button, in the row's coordinates.
    signal pressedAt(point at)
    signal movedTo(point at)
    signal released()
    signal canceled()
    // Right click, the "..." button or the keyboard (Menu key, Shift+F10).
    signal menuRequested(point at, bool fromKeyboard)
    // Enter or Space.
    signal activated()

    // padding 6px top and bottom around the 44px cover.
    implicitHeight: 44 + 2 * 6
    activeFocusOnTab: true
    z: lifted ? 3 : 0
    Accessible.role: Accessible.Button
    Accessible.name: title

    transform: [shift, headingRoom]

    Translate {
        id: headingRoom

        y: row.headingShift

        Behavior on y {
            enabled: !Motion.reduced
            NumberAnimation { duration: Motion.listGlide; easing: Motion.water }
        }
    }

    Translate {
        id: shift

        x: !row.dismissing ? row.swipe : Direction.mirrored ? row.width : -row.width
        y: row.carried

        Behavior on x {
            enabled: !row.swiping && !Motion.reduced
            NumberAnimation { duration: Motion.queueRowSettle; easing: Motion.ease }
        }
        Behavior on y {
            enabled: !row.lifted && !Motion.reduced
            NumberAnimation { duration: Motion.queueRowSettle; easing: Motion.ease }
        }
    }

    Timer {
        running: row.dismissing
        interval: 600
        onTriggered: row.dismissing = false
    }

    Keys.onMenuPressed: row.menuRequested(Qt.point(Direction.place(12, 0, row.width), row.height - 8), true)
    Keys.onReturnPressed: row.activated()
    Keys.onEnterPressed: row.activated()
    Keys.onSpacePressed: row.activated()

    Shortcut {
        sequence: "Shift+F10"
        enabled: row.activeFocus
        onActivated: row.menuRequested(Qt.point(Direction.place(12, 0, row.width), row.height - 8), true)
    }

    HoverHandler {
        id: hover
    }

    BoxShadow {
        anchors.fill: parent
        visible: row.lifted
        layers: Theme.shadowFlyout
        radius: Theme.radiusMd
    }

    // The strip the row uncovers as it moves left: just right of the row,
    // so it fills exactly the gap the row leaves.
    Rectangle {
        x: Direction.place(row.width, width, row.width)
        width: Math.max(0, Direction.mirrored ? shift.x : -shift.x)
        height: row.height
        visible: width > 0
        radius: Theme.radiusMd
        color: row.swipeArmed || row.dismissing ? Theme.danger : Qt.alpha(Theme.danger, 0.16)

        Icon {
            anchors.centerIn: parent
            visible: parent.width > 36
            name: "trash"
            size: 18
            color: row.swipeArmed || row.dismissing ? "white" : Theme.danger
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusMd
        color: row.lifted || row.swiping ? Theme.surfaceAlt : "transparent"

        HoverTint {
            radius: parent.radius
            color: row.hoverColor
            shown: hover.hovered && !row.lifted && !row.swiping
        }
    }

    PressRipple {
        radius: Theme.radiusMd
    }

    // box-shadow: inset 0 2px 0 accent (before) or inset 0 -2px 0 (after).
    Rectangle {
        y: row.dropEdge < 0 ? 0 : row.height - height
        width: row.width
        height: 2
        visible: row.dropEdge !== 0
        color: Theme.accentColor
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        preventStealing: true
        cursorShape: row.lifted ? Qt.ClosedHandCursor : Qt.ArrowCursor
        onPressed: event => event.button === Qt.RightButton ? row.menuRequested(Qt.point(event.x, event.y), false) : row.pressedAt(Qt.point(event.x, event.y))
        onPositionChanged: event => row.movedTo(Qt.point(event.x, event.y))
        onReleased: row.released()
        onCanceled: row.canceled()
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8
        spacing: 12

        ArtTile {
            Layout.preferredWidth: 44
            Layout.preferredHeight: 44
            radius: Theme.radiusMd
            source: row.artworkUrl
            artworkId: row.artworkId
            onDark: row.onDark
        }

        Column {
            Layout.fillWidth: true
            Layout.minimumWidth: 0

            // .queue-title-line: the title, its download mark 6px after.
            Row {
                width: parent.width
                spacing: 6

                AppText {
                    width: Math.min(implicitWidth, parent.width - (queueMark.visible ? queueMark.width + 6 : 0))
                    text: row.title
                    font: Theme.trackTitle
                    lineHeight: Theme.lineHeightTrackTitle
                    lineHeightMode: Text.FixedHeight
                    color: row.titleColor
                    elide: Text.ElideRight
                }

                DownloadMark {
                    id: queueMark

                    anchors.verticalCenter: parent.verticalCenter
                    remoteUrl: row.remoteUrl
                }
            }

            AppText {
                width: parent.width
                text: Direction.parts(row.artistLine)
                font: Theme.trackArtist
                lineHeight: Theme.lineHeightTrackArtist
                lineHeightMode: Text.FixedHeight
                color: row.subColor
                elide: Text.ElideRight
            }
        }

        AppText {
            // Keeps its place while the length is not known.
            Layout.minimumWidth: 22
            text: row.durationText
            font: Theme.queueDuration
            color: row.subColor
        }

        // .queue-more: a 28px round button, margin 0 -4px 0 -6px.
        T.AbstractButton {
            id: more

            Layout.preferredWidth: 28
            Layout.preferredHeight: 28
            Layout.leftMargin: -6
            Layout.rightMargin: -4
            padding: 0
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            Accessible.name: qsTr("More options for %1").arg(row.title)
            onClicked: row.menuRequested(more.mapToItem(row, Direction.place(more.width, 0, more.width), more.height), more.visualFocus)

            background: Rectangle {
                radius: more.width / 2
                color: more.hovered ? row.hoverColor : "transparent"

                ColorFade on color {}

                FocusRing {
                    shown: more.visualFocus
                    controlRadius: more.width / 2
                    offset: -2
                }
            }

            contentItem: Item {
                Icon {
                    anchors.centerIn: parent
                    name: "more"
                    size: 18
                    color: more.hovered ? row.titleColor : row.subColor

                    ColorFade on color {}
                }
            }

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
        }
    }

    // :focus-visible: a 2px accent outline inside the row.
    FocusRing {
        shown: row.activeFocus
        controlRadius: Theme.radiusMd
        offset: -2
    }
}
