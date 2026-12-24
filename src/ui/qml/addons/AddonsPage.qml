import QtQuick
import LastMusicPlayer

// The addons that find music for the app, in Settings' centred column.
Item {
    id: page

    implicitHeight: column.implicitHeight + 32 + 48

    Column {
        id: column

        width: Math.min(page.width - 2 * 40, 820)
        anchors.horizontalCenter: parent.horizontalCenter
        y: 32
        spacing: 28

        AppText {
            width: parent.width
            text: qsTr("Addons")
            font.family: SettingsStyle.family
            font.pixelSize: 30
            font.weight: Font.Bold
            color: SettingsStyle.title
            elide: Text.ElideRight
            Accessible.role: Accessible.Heading
        }

        AddonCard {
            width: parent.width
            title: qsTr("Melometa")
            iconName: "music-note"
            description: qsTr("Search and browse music from around the world")
            pausedText: App.addons.pausedText
            checked: App.addons.melometaOn
            onChangeRequested: value => App.addons.setMelometaOn(value)
        }
    }
}
