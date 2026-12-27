pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Every country with music lists of its own (App.world), after the whole
// world.
Column {
    id: page

    readonly property int spacingBetween: 12
    readonly property int narrowestCard: 188
    readonly property real inner: width - leftPadding - rightPadding
    // As many columns as fit, of the counts that leave no short last row.
    readonly property int columns: {
        const fitting = Math.max(1, Math.floor((inner + spacingBetween) / (narrowestCard + spacingBetween)))
        const count = App.world.countries.count
        for (let columns = fitting; columns > fitting / 2 && columns > 1; --columns) {
            if (count % columns === 0)
                return columns
        }
        return fitting
    }

    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane
    leftPadding: Direction.mirrored ? rightGutter : Theme.contentGutter
    rightPadding: Direction.mirrored ? Theme.contentGutter : rightGutter
    bottomPadding: 40

    WorldPageHeader {
        width: page.inner
        title: qsTr("Around the world")
    }

    CompactEmptyState {
        width: page.inner
        visible: App.world.countries.count === 0 && App.world.error !== ""
        compact: false
        text: App.world.error
    }

    CountryCardSkeletons {
        width: page.inner
        visible: App.world.loading
        columns: page.columns
        spacing: page.spacingBetween
    }

    Grid {
        width: page.inner
        columns: page.columns
        spacing: page.spacingBetween

        Repeater {
            model: App.world.countries

            CountryCard {
                id: country

                required property int index

                width: (page.inner - page.spacingBetween * (page.columns - 1)) / page.columns
                showsArtists: App.world.countries.hasArtists
                onClicked: App.world.openCountry(country.index)
            }
        }
    }
}
