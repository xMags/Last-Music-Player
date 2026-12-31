pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A shelf's cards before they are built, or while they are on their way: as
// many placeholder cards as the row shows, where the real ones will stand.
Item {
    id: root

    required property real cardWidth
    required property int coverHeight
    required property int cardHeight
    required property int cardSpacing
    // Round covers (artist cards) get round blocks.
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
                model: Math.max(0, Math.ceil((root.width + root.cardSpacing) / (root.cardWidth + root.cardSpacing)))

                SkeletonCard {
                    width: root.cardWidth
                    coverHeight: root.coverHeight
                    round: root.round
                    centred: root.centred
                    hasText: root.cardHeight > root.coverHeight
                }
            }
        }
    }
}
