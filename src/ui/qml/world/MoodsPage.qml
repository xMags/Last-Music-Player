pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Every mood, of which Home shows a row.
MusicCategoriesPage {
    id: page

    title: qsTr("Moods")
    categories: App.home.worldMoods
    notLoadedText: qsTr("The moods didn't load")
    kindIcon: "sparkle"
    onRetryRequested: App.home.retryCatalog()
    columns: Math.max(2, Math.floor((inner + spacingBetween) / (narrowestCard + spacingBetween)))
    spacingBetween: 25
    tileHeight: Math.round(tileWidth * 4 / 3)

    // As in Home's rows.
    readonly property int narrowestCard: 155

    delegate: MoodCard {
        id: mood

        required title

        width: page.tileWidth
        moving: inView.inView
        onClicked: page.opened(mood.index)

        InViewWatch {
            id: inView

            target: mood
        }
    }
}
