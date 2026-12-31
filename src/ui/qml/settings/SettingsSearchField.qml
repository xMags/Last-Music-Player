import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The search field of Settings. What is typed is SettingsStyle.query; Escape empties it.
Rectangle {
    id: searchField

    function clear() {
        input.clear()
    }

    implicitWidth: 240
    implicitHeight: 36
    radius: height / 2
    color: Theme.neutral
    border.width: 1
    border.color: input.activeFocus ? Theme.accentColor : Theme.stroke

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 6
        spacing: 10

        Icon {
            name: "browse"
            size: 16
            color: SettingsStyle.description
        }

        TextInput {
            id: input

            Layout.fillWidth: true
            font.family: SettingsStyle.family
            font.pixelSize: 14
            color: SettingsStyle.title
            selectionColor: Theme.accentSoft
            selectedTextColor: SettingsStyle.title
            selectByMouse: true
            clip: true
            horizontalAlignment: Direction.mirrored ? TextInput.AlignLeft : undefined
            Accessible.role: Accessible.EditableText
            Accessible.name: qsTr("Search settings")
            onTextChanged: SettingsStyle.query = text
            Keys.onEscapePressed: event => {
                event.accepted = input.text !== ""
                input.clear()
            }

            AppText {
                anchors.fill: parent
                visible: input.text === ""
                text: qsTr("Search settings")
                font: input.font
                color: SettingsStyle.description
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
        }

        IconButton {
            opacity: input.text !== "" ? 1 : 0
            enabled: input.text !== ""
            implicitWidth: 28
            implicitHeight: 28
            iconSize: 14
            iconName: "close"
            shape: IconButton.Round
            Accessible.name: qsTr("Clear search")
            onClicked: input.clear()
        }
    }

    PressOutside {
        field: searchField
        active: input.activeFocus
        onPressed: input.focus = false
    }

    HoverHandler { cursorShape: Qt.IBeamCursor }

    TapHandler { onTapped: input.forceActiveFocus() }
}
