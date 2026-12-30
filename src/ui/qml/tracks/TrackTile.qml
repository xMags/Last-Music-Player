import QtQuick
import LastMusicPlayer

// One song in the grid form (common.ts gridCard): a Card with the cover, the
// title and the artist. The playing song's title takes the accent.
Card {
    id: tile

    required title
    required artworkUrl
    required artworkId
    required property string artist
    required property bool playing
    required property bool unavailable
    required property string unavailableReason
    required property string sourceKey
    required remoteUrl

    // The song's file on this PC is gone.
    readonly property bool fileMissing: (App.missingFiles?.revision ?? 0) > 0 && App.missingFiles.contains(sourceKey)
    readonly property bool cannotPlay: unavailable || fileMissing
    readonly property string cannotPlayReason: fileMissing ? App.missingFiles.reason : unavailableReason

    subtitle: cannotPlay ? cannotPlayReason : artist
    titleColor: playing ? Theme.accentColor : Theme.fg
    opacity: cannotPlay ? 0.55 : 1
}
