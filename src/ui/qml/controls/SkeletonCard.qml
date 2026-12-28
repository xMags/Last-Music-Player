import QtQuick
import LastMusicPlayer

// One card on its way: the cover and, unless it is a cover alone, the name
// and the line under it, each in the middle of the line Card gives it.
Item {
    id: card

    property bool round: false
    // Whether the text stands in the middle, as Card.centred.
    property bool centred: round
    property bool hasText: true
    property real coverHeight: width

    readonly property real textTop: card.coverHeight + 12

    implicitWidth: 160
    implicitHeight: card.coverHeight
        + (card.hasText ? 12 + Theme.lineHeightCardTitle + Theme.lineHeightCardSubtitle : 0)

    Skeleton {
        width: card.width
        height: card.coverHeight
        radius: card.round ? width / 2 : Theme.radiusXl
        cover: !card.round
        artist: card.round
    }

    Skeleton {
        visible: card.hasText
        x: card.placed(width)
        y: card.textTop + (Theme.lineHeightCardTitle - height) / 2
        width: card.width * 0.76
        height: 12
        radius: 6
        strong: true
    }

    Skeleton {
        visible: card.hasText
        x: card.placed(width)
        y: card.textTop + Theme.lineHeightCardTitle + (Theme.lineHeightCardSubtitle - height) / 2
        width: card.width * 0.52
        height: 10
        radius: 5
    }

    function placed(barWidth: real): real {
        return card.centred ? (card.width - barWidth) / 2 : Direction.place(0, barWidth, card.width)
    }
}
