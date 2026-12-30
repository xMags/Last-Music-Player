import QtQuick
import LastMusicPlayer

// A Settings row's words, the title and a quieter line under it, after the row's icon.
// `iconName` is an Icons name; `icon` is a button's own property in Qt.
Item {
    id: rowText

    property string title: ""
    property string description: ""
    property string iconName: ""
    property bool descriptionError: false
    readonly property int textInset: iconName !== "" ? SettingsStyle.iconInset : 0

    // Takes the width the row gives it (Layout.fillWidth), not its words'.
    implicitWidth: 0
    implicitHeight: words.implicitHeight

    Icon {
        visible: rowText.iconName !== ""
        name: rowText.iconName !== "" ? rowText.iconName : "settings"
        size: SettingsStyle.iconSize
        anchors.left: parent.left
        y: Math.round((words.implicitHeight - size) / 2)
        color: SettingsStyle.title
    }

    Column {
        id: words

        x: Direction.place(rowText.textInset, width, rowText.width)
        width: rowText.width - rowText.textInset
        spacing: 2

        AppText {
            width: words.width
            text: rowText.title
            font.family: SettingsStyle.family
            font.pixelSize: 14
            color: SettingsStyle.title
            elide: Text.ElideRight
        }

        AppText {
            width: words.width
            visible: rowText.description !== ""
            text: Direction.parts(rowText.description)
            font.family: SettingsStyle.family
            font.pixelSize: 12
            lineHeight: 17
            lineHeightMode: Text.FixedHeight
            color: rowText.descriptionError ? Theme.danger : SettingsStyle.description
            wrapMode: Text.Wrap
        }
    }
}
