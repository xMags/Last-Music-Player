import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// One topic on the first page of Settings; pressed, it opens.
T.AbstractButton {
    id: row

    required property string title
    required property string description
    required property string iconName

    width: parent ? parent.width : 0
    implicitHeight: SettingsStyle.rowHeight
    leftPadding: SettingsStyle.rowInset
    rightPadding: SettingsStyle.rowInset
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.Link
    Accessible.name: title
    Accessible.description: description

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: SettingsRowFace {
        row: row
        lit: row.hovered
        pressed: row.down
        focusShown: row.visualFocus
    }

    contentItem: RowLayout {
        spacing: 16

        SettingsRowText {
            Layout.fillWidth: true
            title: row.title
            description: row.description
            iconName: row.iconName
        }

        Icon {
            name: "chevron"
            size: 16
            color: SettingsStyle.description
        }
    }
}
