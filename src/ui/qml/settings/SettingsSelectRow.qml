import QtQuick
import LastMusicPlayer

// A row whose control is a dropdown. `activated` reports the chosen index; the owner writes
// it and binds `currentIndex` back.
SettingsRow {
    id: row

    property var choices: []
    property int currentIndex: 0
    // The dropdown can be turned off, or left out where there is nothing to choose.
    property bool selectEnabled: true
    property bool selectShown: true

    signal activated(int index)

    keywords: choices.join("\n")

    SettingsSelect {
        visible: row.selectShown
        enabled: row.selectEnabled
        model: row.choices
        currentIndex: row.currentIndex
        Accessible.name: row.title
        onActivated: index => row.activated(index)
    }
}
