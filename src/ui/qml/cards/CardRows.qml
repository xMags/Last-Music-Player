import QtQuick

// Cards in rows on a page that scrolls as a whole: as many columns as fit at
// `minimumCardWidth` or more, sharing the width as CardGrid's do. Every card
// exists at once, so a long list belongs in a CardGrid instead.
//
// Delegates take their width from `cardWidth`.
Grid {
    id: root

    property alias model: cards.model
    property alias delegate: cards.delegate
    property int minimumCardWidth: CardSizes.leastWidth(width)

    readonly property real cardWidth: (width - spacing * (columns - 1)) / columns

    columns: Math.max(1, Math.floor((width + spacing) / (minimumCardWidth + spacing)))
    spacing: 20

    Repeater {
        id: cards
    }
}
