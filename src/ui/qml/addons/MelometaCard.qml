pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Melometa, which finds music, over a wall of covers.
BuiltInAddonCard {
    id: card

    name: qsTr("Melometa")
    sentence: qsTr("Search and browse music from around the world.")
    abilities: [
        { icon: "browse", label: qsTr("Search") },
        { icon: "home", label: qsTr("Home") },
        { icon: "lyrics", label: qsTr("Lyrics") },
        { icon: "picture", label: qsTr("Covers") }
    ]
    switchedOn: App.addons.melometaOn
    paused: App.addons.paused
    colour: AddonsStyle.melometa
    logo: MelometaLogo {
        quiet: card.quiet
    }
    picture: CoverWall {}
    onSwitchRequested: value => App.addons.setMelometaOn(value)
}
