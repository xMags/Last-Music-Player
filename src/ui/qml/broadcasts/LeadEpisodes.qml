pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// What to go on with (App.podcasts.leads), as equal cards in one row. While the new
// episodes are asked for, the places they may take are held.
PodcastSection {
    id: root

    // Narrower than this, one card less fits.
    readonly property int wideWidth: 860
    readonly property int gap: 20
    readonly property int columns: width >= wideWidth ? 4 : 3
    readonly property int places: App.podcasts.latestLoading ? columns : App.podcasts.leads.count
    readonly property real cardWidth: Math.floor((width - gap * (columns - 1)) / columns)

    signal menuRequested(int index, Item card, point at, bool fromKeyboard)

    visible: places > 0
    topPadding: 0
    title: App.podcasts.leadsStarted ? qsTr("Continue listening") : qsTr("Listen now")

    Binding {
        target: App.podcasts
        property: "leadColumns"
        value: root.columns
        when: root.width > 0
        restoreMode: Binding.RestoreNone
    }

    Row {
        spacing: root.gap

        Repeater {
            model: App.podcasts.leads

            LeadEpisodeCard {
                id: card

                required property int index

                width: root.cardWidth
                onClicked: App.podcasts.toggleEpisode(App.podcasts.leads, card.index)
                onPodcastRequested: App.podcasts.openPodcastOf(App.podcasts.leads, card.index)
                onMenuRequested: (at, fromKeyboard) => root.menuRequested(card.index, card, at, fromKeyboard)
            }
        }

        Repeater {
            model: Math.max(0, root.places - App.podcasts.leads.count)

            SkeletonGroup {
                width: root.cardWidth
                // As high as a card.
                height: width + 96

                Skeleton {
                    anchors.fill: parent
                    radius: 16
                }
            }
        }
    }
}
