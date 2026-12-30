import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// A card that opens to show the rows inside it. `value` says at its end what is set there.
// The owner flips `open` on `toggled`. A search opens it for the rows it finds.
Item {
    id: fold

    property string title: ""
    property string description: ""
    property string iconName: ""
    property string value: ""
    property bool open: false
    property bool shown: true
    // What it holds cannot be used in this version: its words fade.
    property bool faded: false
    default property alias rows: body.data

    readonly property bool searching: SettingsStyle.needle !== ""
    readonly property bool opened: open || searching

    signal toggled()

    width: parent ? parent.width : 0
    visible: shown
    implicitHeight: header.visible ? header.implicitHeight + slot.height : 0

    SettingsSearchable {
        id: search

        row: fold
        searchText: fold.title + "\n" + fold.description
    }

    Rectangle {
        anchors.fill: parent
        visible: header.visible
        radius: SettingsStyle.cardRadius
        color: SettingsStyle.card
        border.width: 1
        border.color: SettingsStyle.cardBorder
    }

    T.AbstractButton {
        id: header

        width: parent.width
        visible: search.matches || body.implicitHeight > 0
        implicitHeight: Math.max(SettingsStyle.rowHeight, layout.implicitHeight + 2 * SettingsStyle.rowPadding)
        leftPadding: SettingsStyle.rowInset
        rightPadding: SettingsStyle.rowInset
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.Button
        Accessible.name: fold.title
        Accessible.description: [fold.description, fold.value].filter(text => text !== "").join(", ")
        onClicked: fold.toggled()

        HoverHandler { cursorShape: Qt.PointingHandCursor }

        background: Rectangle {
            topLeftRadius: SettingsStyle.cardRadius
            topRightRadius: SettingsStyle.cardRadius
            bottomLeftRadius: slot.height > 0 ? 0 : SettingsStyle.cardRadius
            bottomRightRadius: bottomLeftRadius
            color: header.down ? SettingsStyle.cardPressed : header.hovered ? SettingsStyle.cardHover : "transparent"
            border.width: 1
            border.color: slot.height > 0 ? "transparent" : SettingsStyle.cardBorder

            FocusRing {
                shown: header.visualFocus
                controlRadius: SettingsStyle.cardRadius
                offset: -Theme.focusRingWidth
            }
        }

        contentItem: RowLayout {
            id: layout

            opacity: fold.faded ? Theme.disabledOpacity : 1
            spacing: 16

            SettingsRowText {
                Layout.fillWidth: true
                title: fold.title
                description: fold.description
                iconName: fold.iconName
            }

            AppText {
                Layout.maximumWidth: header.width / 2
                visible: fold.value !== ""
                text: fold.value
                font.family: SettingsStyle.family
                font.pixelSize: 13
                color: SettingsStyle.description
                elide: Text.ElideRight
            }

            Icon {
                name: "chevron"
                size: 16
                color: SettingsStyle.description
                rotation: fold.opened && body.implicitHeight > 0 ? 270 : 90

                Behavior on rotation {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: Motion.chevronTurn; easing: Motion.ease }
                }
            }
        }
    }

    Item {
        id: slot

        y: header.implicitHeight
        width: parent.width
        height: fold.opened ? body.implicitHeight : 0
        visible: height > 0
        clip: true

        Behavior on height {
            enabled: !Motion.reduced && !fold.searching
            NumberAnimation { duration: Motion.chevronTurn; easing: Motion.water }
        }

        SettingsFoldBody {
            id: body

            width: parent.width
            showsAll: fold.open && search.matches
        }
    }
}
