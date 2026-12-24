import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// A whole row that picks one of several choices: the mark of the picked one
// sits where other rows have their icon. Laid out as SettingsRow. The owner
// sets `picked`, so a choice made on another device shows here too, and
// changes the setting on `clicked`.
T.AbstractButton {
    id: row

    property string title: ""
    property string description: ""
    property bool picked: false
    property bool shown: true

    width: parent ? parent.width : 0
    visible: shown && search.matches
    implicitHeight: 1 + 14 + Math.max(44, layout.implicitHeight) + 14
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus

    Accessible.role: Accessible.RadioButton
    Accessible.name: row.title
    Accessible.description: row.description
    Accessible.checkable: true
    // The button writes its own `checkable` here; it is one all the same.
    Accessible.onCheckableChanged: Accessible.checkable = true
    checked: row.picked
    Accessible.checked: row.picked

    SettingsRowLine { row: row }

    SettingsSearchable {
        id: search

        row: row
        searchText: row.title + "\n" + row.description
    }

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Item {
        FocusRing {
            shown: row.visualFocus
            controlRadius: 12
            offset: -2 - Theme.focusRingWidth
        }
    }

    contentItem: Item {
        RowLayout {
            id: layout

            x: 20
            y: 15
            width: parent.width - 2 * 20
            height: Math.max(44, implicitHeight)
            spacing: 0

            Item {
                Layout.preferredWidth: SettingsStyle.iconInset
                Layout.preferredHeight: mark.height
                Layout.alignment: Qt.AlignVCenter

                Rectangle {
                    id: mark

                    anchors.left: parent.left
                    anchors.leftMargin: 1
                    width: 18
                    height: 18
                    radius: 9
                    color: "transparent"
                    border.width: row.picked ? 5 : 1
                    border.color: row.picked ? Theme.accentColor : Theme.fgTertiary
                }
            }

            SettingsRowText {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                title: row.title
                description: row.description
            }
        }
    }
}
