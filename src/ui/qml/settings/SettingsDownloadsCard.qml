import QtQuick
import LastMusicPlayer

// Downloads: what is on this PC with Open, the folder, then what is kept and
// when it downloads. Removing them all is in Privacy and data. Shown where
// songs can be downloaded.
SettingsSection {
    title: qsTr("Downloads")

    SettingsRow {
        title: qsTr("Downloaded songs")
        iconName: "download"
        description: App.offline.storedSummary

        SettingsButton {
            text: qsTr("Open")
            onClicked: App.navigator.openView(Route.Offline)
        }
    }

    SettingsRow {
        title: qsTr("Download folder")
        iconName: "folder-download"
        description: App.offline.folder

        SettingsButton {
            text: qsTr("Change")
            onClicked: App.offline.chooseFolder()
        }
    }

    SettingsSwitchRow {
        title: qsTr("Download Liked Songs")
        iconName: "heart"
        description: App.offline.autoLiked ? qsTr("On · every song you like is kept on this PC")
                                           : qsTr("Off · only songs you download yourself")
        checked: App.offline.autoLiked
        onChangeRequested: value => App.offline.autoLiked = value
    }

    SettingsSwitchRow {
        title: qsTr("Keep recently played songs")
        iconName: "history"
        description: qsTr("Songs you play are saved on this PC for later.")
        checked: App.offline.keepRecent
        onChangeRequested: value => App.offline.keepRecent = value
    }

    SettingsSwitchRow {
        title: qsTr("Download only on Wi-Fi")
        iconName: "wifi"
        description: qsTr("Wait for a connection that does not count against a data plan.")
        checked: App.offline.avoidMetered
        onChangeRequested: value => App.offline.avoidMetered = value
    }

    SettingsSwitchRow {
        title: qsTr("Download on battery")
        iconName: "battery"
        description: qsTr("Keep downloading when the PC is not plugged in.")
        checked: App.offline.onBattery
        onChangeRequested: value => App.offline.onBattery = value
    }
}
