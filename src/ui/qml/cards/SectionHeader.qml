import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// The heading of a shelf or a section: its large title, with an arrow beside it
// when it leads to a page with all of it. A small link (an order, "Show all") and
// extra controls, given as children, stand at the far right.
RowLayout {
    id: header

    property string title: ""
    // .section-pill: a small label right after the title (catalogue pages).
    property string pill: ""
    // The title and its arrow lead to all of the section.
    property bool opensAll: false
    property string linkText: ""
    property font linkFont: Theme.sectionLink
    // The section's name is not known yet either.
    property bool pending: false
    default property alias trailing: trailingSlot.data

    signal linkClicked()
    signal allRequested()

    spacing: 14

    SkeletonLine {
        Layout.fillWidth: true
        visible: header.pending && header.title === ""
        font: Theme.sectionTitle
        lineHeight: Theme.lineHeightSectionTitle
        lineHeightMode: Text.FixedHeight
        barWidth: 200
        strong: true
    }

    AppText {
        visible: header.title !== "" || !header.pending
        // Whole pixels, rounded up: the layout snaps widths down, and a title
        // a fraction of a pixel short of its text would elide ("Your mix…").
        Layout.minimumWidth: 0
        Layout.preferredWidth: Math.ceil(implicitWidth)
        Layout.maximumWidth: Math.ceil(implicitWidth)
        Layout.fillWidth: true
        text: header.title
        font: Theme.sectionTitle
        lineHeight: Theme.lineHeightSectionTitle
        lineHeightMode: Text.FixedHeight
        color: Theme.fg
        elide: Text.ElideRight

        HoverHandler {
            id: titlePointer

            enabled: header.opensAll
            cursorShape: Qt.PointingHandCursor
        }

        TapHandler {
            enabled: header.opensAll
            onTapped: header.allRequested()
        }
    }

    T.AbstractButton {
        id: arrow

        readonly property bool pointedAt: titlePointer.hovered || arrow.hovered
        readonly property real nudge: arrow.pointedAt && !Motion.reduced ? 3 : 0

        Layout.alignment: Qt.AlignVCenter
        // Closer to the title than the other parts are.
        Layout.leftMargin: -8
        // The letters stand a little below the middle of their line.
        Layout.topMargin: 3
        visible: header.opensAll
        implicitWidth: 22
        implicitHeight: 22
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.name: qsTr("See all: %1").arg(header.title)
        onClicked: header.allRequested()

        HoverHandler { cursorShape: Qt.PointingHandCursor }

        contentItem: Icon {
            name: "chevron"
            size: 22
            color: arrow.pointedAt ? Theme.fgSecondary : Theme.fgTertiary
            transform: Translate {
                x: Direction.mirrored ? -arrow.nudge : arrow.nudge

                Behavior on x {
                    NumberAnimation { duration: Motion.chipFade; easing: Motion.ease }
                }
            }
        }

        background: FocusRing {
            shown: arrow.visualFocus
            controlRadius: 4
        }
    }

    // .section-pill: 10px 600, 0.04em, upper case, the secondary colour on
    // the neutral fill with a hairline, padded 3px 9px, fully round.
    Rectangle {
        Layout.alignment: Qt.AlignVCenter
        visible: header.pill !== ""
        implicitWidth: pillText.implicitWidth + 2 * 9
        implicitHeight: pillText.implicitHeight + 2 * 3
        radius: height / 2
        color: Theme.neutral
        border.width: 1
        border.color: Theme.stroke

        AppText {
            id: pillText

            anchors.centerIn: parent
            text: header.pill.toUpperCase()
            font: Theme.sectionPill
            lineHeight: Theme.lineHeightSectionPill
            lineHeightMode: Text.FixedHeight
            color: Theme.fgSecondary
        }
    }

    // margin-left: auto on the link: everything else stays by the title.
    Item {
        Layout.fillWidth: true
    }

    Row {
        id: trailingSlot

        Layout.alignment: Qt.AlignVCenter
        spacing: 10
    }

    LinkButton {
        Layout.alignment: Qt.AlignVCenter
        visible: header.linkText !== ""
        text: header.linkText
        labelFont: header.linkFont
        onClicked: header.linkClicked()
    }
}
