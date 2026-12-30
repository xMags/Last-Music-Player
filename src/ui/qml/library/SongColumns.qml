import QtQuick
import LastMusicPlayer

// How wide each column of the Songs table is, for its headings and its rows.
QtObject {
    property real tableWidth: 0
    // The longest number that the rows show.
    property int lastNumber: 0

    // Genre and Plays need this much room.
    readonly property bool wide: tableWidth >= 900
    readonly property int cellPadding: 10
    readonly property int edgePadding: Theme.contentGutter
    // Wider only for numbers of more than three digits.
    readonly property int number: Math.max(28, String(lastNumber).length * 9)
    readonly property real title: Math.round(tableWidth * 0.29) - edgePadding + cellPadding
    readonly property real artist: Math.round(tableWidth * 0.22)
    readonly property real genre: wide ? Math.round(tableWidth * 0.13) : 0
    readonly property int time: 76
    readonly property int heart: 52
    readonly property int plays: wide ? 74 : 0
    // Takes what the others leave.
    readonly property real album: tableWidth - 2 * edgePadding - number - title - artist - genre - time - heart - plays
}
