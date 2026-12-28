pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Radiometa, which finds live radio and plays it, beside a few radios.
BuiltInAddonCard {
    id: card

    name: qsTr("Radiometa")
    sentence: qsTr("Listen to stations from more than 200 countries.")
    abilities: [
        { icon: "radio", label: qsTr("Live radio") },
        { icon: "browse", label: qsTr("Search") }
    ]
    switchedOn: App.addons.radiometaOn
    paused: App.addons.radiometaPaused
    colour: AddonsStyle.radiometa
    roomyWidth: 648
    wordsWidth: 390
    logo: RadiometaLogo {
        quiet: card.quiet
    }
    picture: RadioShelf {
        room: card.room
    }
    onSwitchRequested: value => App.addons.setRadiometaOn(value)
}
