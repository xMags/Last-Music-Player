import QtQuick
import LastMusicPlayer

// Audio Quality: how songs stream, or that the source decides it where there
// is no lower quality to ask for, then the quality of the playing song while
// that is lossless. The quality badge in the player bar opens Settings here.
SettingsSection {
    id: section

    required property bool canChoose
    required property bool dataSaver
    // The playing song's quality and format, or empty.
    required property string quality
    required property string format

    signal dataSaverRequested(bool value)

    title: qsTr("Audio Quality")

    SettingsRadioRow {
        objectName: "bestAvailable"
        shown: section.canChoose
        title: qsTr("Best available")
        description: qsTr("Allow lossless playback when the source supports it.")
        picked: !section.dataSaver
        onClicked: section.dataSaverRequested(false)
    }

    SettingsRadioRow {
        objectName: "dataSaver"
        shown: section.canChoose
        title: qsTr("Data Saver")
        description: qsTr("Stream at lower quality on metered networks.")
        picked: section.dataSaver
        onClicked: section.dataSaverRequested(true)
    }

    SettingsRow {
        objectName: "sourceQuality"
        shown: !section.canChoose
        title: qsTr("Source quality")
        iconName: "gauge"
        description: qsTr("Songs play as this source sends them. It has no lower quality to choose.")
    }

    SettingsRow {
        objectName: "nowPlaying"
        shown: section.quality !== ""
        title: qsTr("Now playing")
        iconName: "lossless"
        description: section.quality + " · " + section.format.split(" · ").join(" ")
    }
}
