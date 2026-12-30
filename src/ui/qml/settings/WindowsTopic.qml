import QtQuick
import LastMusicPlayer

// What Discord shows, and how the app fits into Windows.
SettingsGroup {
    id: topic

    title: qsTr("Discord and Windows")

    function shareOnDiscord(share: bool) {
        discord.open = share
        App.settings.discordPresence = share
    }

    SettingsSection {
        shown: App.presenceAvailable
        title: qsTr("Discord Rich Presence")

        SettingsSwitchRow {
            shown: !App.settings.discordPresence
            title: qsTr("Discord")
            iconName: "gamepad"
            description: qsTr("Show what you're listening to. Needs Discord running.")
            checked: false
            onChangeRequested: value => topic.shareOnDiscord(value)
        }

        SettingsFold {
            id: discord

            shown: App.settings.discordPresence
            title: qsTr("Discord")
            iconName: "gamepad"
            description: App.settings.discordSnoozed ? qsTr("Sharing paused until %1").arg(App.settings.discordSnoozeEnd)
                                                     : qsTr("Discord shows what you are listening to")
            value: qsTr("On")
            onToggled: open = !open

            SettingsSwitchRow {
                title: qsTr("Share on Discord")
                iconName: "share"
                checked: App.settings.discordPresence
                onChangeRequested: value => topic.shareOnDiscord(value)
            }

            SettingsSelectRow {
                title: qsTr("Show on Discord")
                iconName: "eye"
                description: App.settings.discordShowSong ? qsTr("The song, artist and cover")
                                                          : qsTr("Only that you are listening, never which song")
                choices: [qsTr("Song and artist"), qsTr("Only that I'm listening")]
                currentIndex: App.settings.discordShowSong ? 0 : 1
                onActivated: index => App.settings.discordShowSong = index === 0
            }

            SettingsSelectRow {
                title: qsTr("Card layout")
                iconName: "layout"
                description: App.settings.discordShowSong ? qsTr("How the song is laid out on your profile")
                                                          : qsTr("Not used while the song is kept private")
                selectEnabled: App.settings.discordShowSong
                choices: App.settings.discordLayoutChoices
                currentIndex: App.settings.discordLayout
                onActivated: index => App.settings.discordLayout = index
            }

            SettingsSelectRow {
                title: qsTr("When paused")
                iconName: "pause"
                description: qsTr("What your profile shows while the music is paused")
                choices: App.settings.discordWhenPausedChoices
                currentIndex: App.settings.discordWhenPaused
                onActivated: index => App.settings.discordWhenPaused = index
            }

            // Only where this PC can cast.
            SettingsSwitchRow {
                shown: App.capabilities.castToDevices
                title: qsTr("Show Cast device")
                iconName: "cast"
                description: App.settings.discordShowCastDevice ? qsTr("Adds the speaker or TV you are casting to")
                                                                : qsTr("Casting looks the same as playing here")
                checked: App.settings.discordShowCastDevice
                onChangeRequested: value => App.settings.discordShowCastDevice = value
            }

            SettingsRow {
                title: qsTr("Pause sharing")
                iconName: "timer"
                description: App.settings.discordSnoozed
                    ? qsTr("Nothing is shared until %1").arg(App.settings.discordSnoozeEnd)
                    : qsTr("Hide your listening from Discord for an hour")

                SettingsButton {
                    text: App.settings.discordSnoozed ? qsTr("Resume now") : qsTr("Pause for 1 hour")
                    onClicked: App.settings.discordSnoozed ? App.settings.resumeDiscordSharing()
                                                           : App.settings.pauseDiscordSharing()
                }
            }
        }
    }

    SettingsSection {
        SettingsSwitchRow {
            title: qsTr("Windows media controls")
            iconName: "monitor-play"
            description: qsTr("Play and pause from the system media controls and the media keys.")
            checked: App.settings.mediaControls
            onChangeRequested: value => App.settings.mediaControls = value
        }

        SettingsSelectRow {
            title: qsTr("When closing the window")
            iconName: "window-close"
            description: App.settings.closeBehavior === 0
                ? qsTr("%1 keeps playing in the notification area").arg(AppInfo.displayName)
                : qsTr("Closing the window quits %1").arg(AppInfo.displayName)
            choices: App.settings.closeChoices
            currentIndex: App.settings.closeBehavior
            onActivated: index => App.settings.closeBehavior = index
        }
    }
}
