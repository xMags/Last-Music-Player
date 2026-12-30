import QtQuick
import LastMusicPlayer

SettingsGroup {
    title: qsTr("Playback")

    SettingsSection {
        SettingsSwitchRow {
            title: qsTr("Only play music on this PC")
            iconName: "laptop"
            description: qsTr("Pauses your addons and account until you turn it off")
            keywords: qsTr("Offline")
            checked: App.source.onlyThisPc
            onChangeRequested: value => App.source.setOnlyThisPc(value)
        }
    }

    SettingsSection {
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
    }

    SettingsSection {
        title: qsTr("Sound")

        SettingsQualityRow {
            canChoose: App.capabilities.chooseLowQualityStreams
            dataSaver: App.settings.dataSaver
            quality: App.playerBar.quality
            format: App.playerBar.qualityDetail
            onDataSaverRequested: value => App.settings.dataSaver = value
        }

        SettingsSelectRow {
            title: qsTr("Output device")
            iconName: "speaker"
            choices: App.audioOutput.choices
            currentIndex: App.audioOutput.currentIndex
            onActivated: index => App.audioOutput.choose(index)
        }

        SettingsEqualizer {}
    }
}
