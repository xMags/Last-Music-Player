import QtQuick
import LastMusicPlayer

// Everything that removes something, mildest first. Each asks before it does; while an
// account step runs the others wait. Music files on disk are never deleted.
SettingsGroup {
    id: topic

    readonly property bool idle: App.dataPrivacy.working === ""
    readonly property bool accountData: App.source.accountShown && App.source.signedIn

    title: qsTr("Privacy and data")

    SettingsSection {
        SettingsRow {
            title: qsTr("Data folder")
            iconName: "folder"
            description: qsTr("Where the library, settings and caches are kept on this PC")

            SettingsButton {
                text: qsTr("Open")
                Accessible.description: qsTr("Data folder")
                onClicked: App.settingsAbout.openDataFolder()
            }
        }
    }

    SettingsSection {
        SettingsRow {
            shown: topic.accountData && App.capabilities.clearServerHistory
            title: qsTr("Clear listening history")
            iconName: "history"
            description: App.dataPrivacy.historySubtitle

            SettingsButton {
                danger: true
                enabled: App.dataPrivacy.hasHistory && topic.idle
                working: App.dataPrivacy.working === "history"
                text: working ? qsTr("Working…") : qsTr("Clear history")
                onClicked: historyDialog.open()
            }
        }

        SettingsRow {
            shown: App.offline.hasAnyDownloads
            title: qsTr("Remove all downloads")
            iconName: "trash"
            description: qsTr("Frees the space they use. Songs stay in your library.")

            SettingsButton {
                danger: true
                text: qsTr("Remove all")
                onClicked: removeDownloadsDialog.open()
            }
        }
    }

    SettingsSection {
        // How clearing the history or resetting the app went.
        feedback: App.dataPrivacy.message
        feedbackError: App.dataPrivacy.messageError

        SettingsRow {
            title: qsTr("Reset settings")
            iconName: "reset"
            description: qsTr("Restore all preferences to their defaults. Your music and data are not affected.")

            SettingsButton {
                danger: true
                text: qsTr("Reset settings")
                onClicked: resetSettingsDialog.open()
            }
        }

        SettingsRow {
            shown: topic.accountData
            title: qsTr("Reset app data")
            iconName: "database"
            description: qsTr("Sign out and erase settings, queue, artwork and audio caches on this computer. Your synced likes, playlists and history stay online.")

            SettingsButton {
                danger: true
                enabled: topic.idle
                working: App.dataPrivacy.working === "reset"
                text: working ? qsTr("Working…") : qsTr("Reset app data")
                onClicked: resetDialog.open()
            }
        }

        SettingsRow {
            title: qsTr("Delete all data")
            iconName: "trash"
            description: App.dataSettings.status !== "" ? App.dataSettings.status
                : qsTr("Clears the library, history, likes, playlists, queues, settings, sign-in and caches. Music files on disk are not deleted.")

            SettingsButton {
                danger: true
                enabled: !App.dataSettings.busy
                working: App.dataSettings.busy
                text: working ? qsTr("Cleaning up…") : qsTr("Delete all data")
                onClicked: {
                    cleanupDialog.text = ""
                    cleanupDialog.errorText = ""
                    cleanupDialog.open()
                }
            }
        }
    }

    ConfirmDialog {
        id: historyDialog

        title: qsTr("Clear listening history?")
        description: qsTr("This permanently removes your synced play history and resets Listen Again and Most Played. Liked songs and playlists stay intact.")
        confirmLabel: qsTr("Clear history")
        danger: true
        onConfirmed: App.dataPrivacy.clearHistory()
    }

    ConfirmDialog {
        id: removeDownloadsDialog

        title: qsTr("Remove all downloads?")
        description: qsTr("This deletes every downloaded song from this PC. Songs stay in your library and can be downloaded again.")
        confirmLabel: qsTr("Remove all")
        danger: true
        onConfirmed: App.offline.removeAll()
    }

    ConfirmDialog {
        id: resetSettingsDialog

        title: qsTr("Reset settings?")
        description: qsTr("Restore all preferences to their defaults? Your music library and data are not affected.")
        confirmLabel: qsTr("Reset")
        danger: true
        onConfirmed: App.settings.resetDefaults()
    }

    ConfirmDialog {
        id: resetDialog

        title: qsTr("Reset %1?").arg(AppInfo.displayName)
        description: qsTr("This signs you out and erases %1 settings, queue, and cached audio on this device. Your synced likes, playlists, and history stay online.").arg(AppInfo.displayName)
        confirmLabel: qsTr("Reset app")
        danger: true
        onConfirmed: App.dataPrivacy.resetAppData()
    }

    TextPromptDialog {
        id: cleanupDialog

        title: qsTr("Delete all data?")
        description: qsTr("This clears the local library database, playback history, liked tracks, playlists, queues, settings, provider config and app caches. Music files on disk are not deleted.")
        fieldLabel: qsTr("Type CLEAN UP to confirm")
        placeholderText: "CLEAN UP"
        submitLabel: qsTr("Delete all data")
        danger: true
        onSubmitted: value => {
            if (App.dataSettings.deleteAll(value))
                cleanupDialog.finish()
            else
                cleanupDialog.errorText = qsTr("Type CLEAN UP in capitals to confirm.")
        }
    }
}
