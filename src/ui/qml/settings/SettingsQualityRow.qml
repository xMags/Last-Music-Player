import QtQuick
import LastMusicPlayer

// How songs stream, or that the source decides it where there is no lower quality to ask
// for; while the playing song is lossless the line says so.
SettingsSelectRow {
    id: row

    required property bool canChoose
    required property bool dataSaver
    // The playing song's quality and format, or empty.
    required property string quality
    required property string format

    signal dataSaverRequested(bool value)

    title: qsTr("Audio quality")
    iconName: "lossless"
    description: quality !== "" ? qsTr("Now playing: %1").arg(quality + " · " + format.split(" · ").join(" "))
        : canChoose ? ""
        : qsTr("Songs play as this source sends them. It has no lower quality to choose.")
    choices: [qsTr("Best available"), qsTr("Data Saver")]
    currentIndex: dataSaver ? 1 : 0
    selectShown: canChoose
    onActivated: index => row.dataSaverRequested(index === 1)
}
