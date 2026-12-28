import QtQuick
import LastMusicPlayer

// Radiometa's logo: a sender between leaf-shaped waves.
AddonLogoTile {
    startColor: AddonsStyle.radiometaLogoStart
    endColor: AddonsStyle.radiometaLogoEnd

    AddonLogoPart {
        outline: "M256 212A44 44 0 0 1 256 300A44 44 0 0 1 256 212Z"
    }

    AddonLogoPart {
        outline: "M184 157A122 122 0 0 0 184 355A348 348 0 0 1 184 157Z"
    }

    AddonLogoPart {
        outline: "M328 157A122 122 0 0 1 328 355A348 348 0 0 0 328 157Z"
    }

    AddonLogoPart {
        fillColor: Qt.rgba(1, 1, 1, 0.72)
        outline: "M130 95A204 204 0 0 0 130 417A393 393 0 0 1 130 95Z"
    }

    AddonLogoPart {
        fillColor: Qt.rgba(1, 1, 1, 0.72)
        outline: "M382 95A204 204 0 0 1 382 417A393 393 0 0 0 382 95Z"
    }
}
