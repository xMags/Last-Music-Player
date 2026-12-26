import QtQuick
import LastMusicPlayer

// Playback: Autoplay, gapless playback, even volume, talking in videos, the
// output device and what closing the window does.
SettingsSection {
    title: qsTr("Playback")

    SettingsSwitchRow {
        title: qsTr("Autoplay")
        iconName: "infinity"
        description: App.settings.autoplay ? qsTr("Keep playing similar music when your queue ends")
                                           : qsTr("Stop when your queue ends")
        checked: App.settings.autoplay
        onChangeRequested: value => App.settings.autoplay = value
    }

    SettingsSwitchRow {
        title: qsTr("Gapless playback")
        iconName: "waveform"
        description: qsTr("Remove silence between consecutive tracks.")
        checked: App.settings.gapless
        onChangeRequested: value => App.settings.gapless = value
    }

    SettingsSwitchRow {
        title: qsTr("Even volume")
        iconName: "volume"
        description: qsTr("Play loud and quiet songs at about the same level.")
        checked: App.settings.evenVolume
        onChangeRequested: value => App.settings.evenVolume = value
    }

    SettingsSwitchRow {
        title: qsTr("Skip talking in videos")
        iconName: "skip-fwd"
        description: qsTr("Go straight to the music when a song plays from a video.")
        shown: App.capabilities.skipTalking
        checked: App.settings.skipTalking
        onChangeRequested: value => App.settings.skipTalking = value
    }

    SettingsSelectRow {
        title: qsTr("Output device")
        iconName: "speaker"
        description: qsTr("Where the sound plays.")
        choices: App.audioOutput.choices
        currentIndex: App.audioOutput.currentIndex
        onActivated: index => App.audioOutput.choose(index)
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
