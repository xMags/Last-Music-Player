import QtQuick
import LastMusicPlayer

// Melometa's logo: two leaves.
AddonLogoTile {
    startColor: AddonsStyle.melometaLogoStart
    endColor: AddonsStyle.melometaLogoEnd

    AddonLogoPart {
        outline: "M247 404C132 380 78 272 96 112C204 158 258 262 247 404Z"
    }

    AddonLogoPart {
        fillColor: Qt.rgba(1, 1, 1, 0.72)
        outline: "M265 404C380 380 434 272 416 112C308 158 254 262 265 404Z"
    }
}
