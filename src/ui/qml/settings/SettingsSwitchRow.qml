import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// A whole row that is a switch: a press or Space anywhere on it flips the setting.
// `changeRequested` reports the new value; the owner writes it and binds `checked` back.
T.AbstractButton {
    id: row

    property string title: ""
    property string description: ""
    // The icon before the words (an Icons name), or none.
    property string iconName: ""
    // Other words a search finds the row by.
    property string keywords: ""
    property bool shown: true

    signal changeRequested(bool value)

    width: parent ? parent.width : 0
    visible: shown && search.matches
    implicitHeight: Math.max(SettingsStyle.rowHeight, layout.implicitHeight + 2 * SettingsStyle.rowPadding)
    leftPadding: SettingsStyle.rowInset
    rightPadding: SettingsStyle.rowInset
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity

    Accessible.role: Accessible.CheckBox
    Accessible.checkable: true
    // The button writes its own `checkable` here; it is one all the same.
    Accessible.onCheckableChanged: Accessible.checkable = true
    Accessible.checked: checked
    Accessible.name: title
    Accessible.description: description

    onClicked: row.changeRequested(!row.checked)

    SettingsSearchable {
        id: search

        row: row
        searchText: [row.title, row.description, row.keywords].join("\n")
    }

    HoverHandler {
        cursorShape: row.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    background: SettingsRowFace {
        row: row
        lit: row.enabled && row.hovered
        pressed: row.down
        focusShown: row.visualFocus
    }

    contentItem: RowLayout {
        id: layout

        spacing: 12

        SettingsRowText {
            Layout.fillWidth: true
            title: row.title
            description: row.description
            iconName: row.iconName
        }

        AppText {
            text: row.checked ? qsTr("On") : qsTr("Off")
            font.family: SettingsStyle.family
            font.pixelSize: 14
            color: SettingsStyle.title
            Accessible.ignored: true
        }

        // Part of the row: a click on it toggles the row like a click anywhere else.
        SettingsSwitch {
            checkable: false
            checked: row.checked
            focusPolicy: Qt.NoFocus
            Accessible.ignored: true
            onClicked: row.changeRequested(!row.checked)
        }
    }
}
