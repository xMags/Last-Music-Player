pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Cards on their way, in whole rows. The sizes are CardGrid's; a page whose
// grid has others sets them here too, so that every card comes in exactly
// where its placeholder stands. `round` is for artists.
Item {
    id: root

    property int rowCount: 2
    property bool round: false
    // False for covers alone (charts).
    property bool hasText: true
    property int minimumCardWidth: CardSizes.leastWidth(width)
    property int columnGap: 20
    property int rowGap: 24

    readonly property int columns:
        Math.max(1, Math.floor((width + columnGap) / (minimumCardWidth + columnGap)))
    readonly property real cardWidth: (width - (columns - 1) * columnGap) / columns

    implicitWidth: 760
    implicitHeight: cards.implicitHeight

    SkeletonGroup {
        anchors.fill: parent

        Grid {
            id: cards

            columns: root.columns
            columnSpacing: root.columnGap
            rowSpacing: root.rowGap

            Repeater {
                model: root.columns * root.rowCount

                SkeletonCard {
                    width: root.cardWidth
                    round: root.round
                    hasText: root.hasText
                }
            }
        }
    }
}
