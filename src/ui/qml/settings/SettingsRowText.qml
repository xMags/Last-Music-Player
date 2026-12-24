import QtQuick
import LastMusicPlayer

// A Settings row's words: the 14px title, then the 12.5px description 2px
// under it, at 1.4 line height. With an `icon`, a 20px icon sits on their
// left, centred on them, and the words start 16px after it (`textInset`).
// `iconName` is an Icons name; `icon` is a button's own property in Qt.
Item {
    id: rowText

    property string title: ""
    property string description: ""
    property string iconName: ""
    property bool titleDanger: false
    property bool descriptionError: false
    // A larger or semibold title (the account's name, the app's name).
    property int titleSize: 14
    property bool titleStrong: false
    // Where the words start: content below the row lines up with them.
    readonly property int textInset: iconName !== "" ? SettingsStyle.iconInset : 0

    // Takes the width the row gives it (Layout.fillWidth), not its words'.
    implicitWidth: 0
    implicitHeight: words.implicitHeight

    Icon {
        visible: rowText.iconName !== ""
        name: rowText.iconName !== "" ? rowText.iconName : "settings"
        size: 20
        anchors.left: parent.left
        y: Math.round((words.implicitHeight - size) / 2)
        color: rowText.titleDanger ? SettingsStyle.dangerText : SettingsStyle.title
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
            font.pixelSize: rowText.titleSize
            font.weight: rowText.titleStrong ? Font.DemiBold : Font.Normal
            color: rowText.titleDanger ? SettingsStyle.dangerText : SettingsStyle.title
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
