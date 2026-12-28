pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Radiometa, which finds live radio and plays it, beside a few radios.
AddonCard {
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
    pictureReach: AddonsStyle.shelfReach
    logo: RadiometaLogo {
        quiet: card.quiet
    }
    picture: AddonShelf {
        objects: ["old-hindi", "seventies", "two-thousands"].map(radio => "image://placeholder/radio/" + radio)
        room: card.room
    }
    onSwitchRequested: value => App.addons.setRadiometaOn(value)
}
