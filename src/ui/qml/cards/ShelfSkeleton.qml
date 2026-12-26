pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A shelf's cards before they are built, or while they are on their way: as
// many placeholder cards as the row shows, where the real ones will stand.
Item {
    id: root

    required property int cardWidth
    required property int cardHeight
    required property int cardSpacing
    // Round covers (artist cards) get round blocks and a person glyph.
    property bool round: false
    property bool centred: round
    // The cards are still being asked for, not only waiting to be built.
    property bool loading: false

    clip: true

    SkeletonGroup {
        anchors.fill: parent
        loading: root.loading

        Row {
            spacing: root.cardSpacing

            Repeater {
                model: Math.ceil((root.width + root.cardSpacing) / (root.cardWidth + root.cardSpacing))

                SkeletonCard {
                    width: root.cardWidth
                    round: root.round
                    centred: root.centred
                    hasText: root.cardHeight > root.cardWidth
                }
            }
        }
    }
}
