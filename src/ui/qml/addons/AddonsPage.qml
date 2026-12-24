pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The addons that find and play music for the app, in Settings' centred
// column: Melometa, then the playback addons in the order they are asked.
Item {
    id: page

    implicitHeight: column.implicitHeight + 32 + 48

    Column {
        id: column

        width: Math.min(page.width - 2 * 40, 820)
        anchors.horizontalCenter: parent.horizontalCenter
        y: 32
        spacing: 12

        RowLayout {
            width: parent.width
            // The cards start 28px below.
            height: implicitHeight + 16

            AppText {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                text: qsTr("Addons")
                font.family: SettingsStyle.family
                font.pixelSize: 30
                font.weight: Font.Bold
                color: SettingsStyle.title
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
            }

            SettingsButton {
                Layout.alignment: Qt.AlignTop
                text: qsTr("Add a playback addon")
                onClicked: addDialog.open()
            }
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

        Repeater {
            model: App.addons.playbackAddons

            AddonCard {
                required property int index
                required property string addonId
                required property string name
                required property string address
                required property bool switchedOn

                width: column.width
                title: name
                iconName: "play"
                description: qsTr("Plays songs · %1").arg(address)
                pausedText: App.addons.pausedText
                checked: switchedOn && !paused
                removable: true
                canMoveUp: index > 0
                onChangeRequested: value => App.addons.setPlaybackAddonOn(addonId, value)
                onMoveUpRequested: App.addons.movePlaybackAddonUp(addonId)
                onRemoveRequested: {
                    removeDialog.addonId = addonId
                    removeDialog.addonName = name
                    removeDialog.open()
                }
            }
        }
    }

    AddAddonDialog {
        id: addDialog
    }

    SettingsConfirmDialog {
        id: removeDialog

        property string addonId: ""
        property string addonName: ""

        title: qsTr("Remove %1?").arg(addonName)
        description: qsTr("Songs stop playing through it, and its key is deleted from this PC. You can add it again.")
        confirmLabel: qsTr("Remove")
        onConfirmed: App.addons.removePlaybackAddon(addonId)
    }
}
