pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// One section of Home (a row of App.home.sections): its tier label when it
// starts a tier, then its body by kind. A shelf's cards are built when the
// section comes near the visible part of the page or when its turn in the
// page's staged build comes, whichever is first; until then the shelf shows
// skeleton cards at the same height, so nothing below it moves.
Column {
    id: section

    required property string key
    required property string title
    required property string tier
    required property string kind
    required property bool link
    // Its content is still being asked for (HomeSectionListModel::Section).
    required property bool pending
    // The page: menus open in its coordinates.
    required property Item page
    required property StagedBuild stage
    required property TrackMenus menus
    required property ActionMenu cardMenu
    required property ActionMenu itemMenu

    readonly property TrackListModel shelfModel: key === "listenAgain" ? App.home.listenAgain
        : key === "mostPlayed" ? App.home.mostPlayed
        : key === "liked" ? App.home.liked
        : key === "recentlyAdded" ? App.home.recentlyAdded
        : section.pending ? null
        : App.home.addonSongs(key)
    readonly property CatalogCardModel cardModel:
        section.kind === "catalog" && !section.pending ? App.home.catalogShelf(section.key) : null

    // Rows of moods, of genres and of countries, and how many decades; the rest
    // are behind "See all".
    readonly property int categoryRows: 2
    readonly property int decadeCount: 4

    // This section's turn in the staged build (0 until it has one).
    property int ticket: 0
    property bool cardsBuilt: false

    // Keep each shelf's controls and horizontal position. Only the artwork
    // leaves memory when the shelf is more than a screen away.
    readonly property real coverBuffer: sectionInView.viewport?.height ?? 0
    readonly property bool coversActive: visible && y > 0
        && sectionInView.overlaps(-coverBuffer, height + 2 * coverBuffer)

    // Built once, then kept. A section counts as near view only once the
    // page has placed it (y > 0: the search field and greeting come first),
    // since every new section starts at the top before layout.
    Binding on cardsBuilt {
        when: (section.y > 0 && sectionInView.inView)
            || (section.ticket > 0 && section.stage.served >= section.ticket)
        value: true
        restoreMode: Binding.RestoreNone
    }

    signal searchRequested()

    Component.onCompleted: section.ticket = section.stage.take()

    // Not drawn while it lies wholly outside the visible part of the page.
    opacity: sectionInView.inView ? 1 : 0

    InViewWatch {
        id: sectionInView

        target: section
    }

    // .home-tier's 18px under the label collapses with a catalogue shelf's
    // 28px top margin and a chart row's 30px.
    HomeTierLabel {
        text: section.tier
        below: section.kind === "catalog" ? 28 : section.kind === "charts" ? 30 : 18
    }

    Loader {
        width: parent.width
        sourceComponent: section.kind === "hero" ? heroSection
            : section.kind === "mixes" ? mixesSection
            : section.kind === "catalog" ? catalogSection
            : section.kind === "charts" ? chartsSection
            : section.kind === "countries" ? worldCountriesSection
            : section.kind === "moods" ? worldMoodsSection
            : section.kind === "genres" ? worldGenresSection
            : section.kind === "decades" ? worldDecadesSection
            : section.kind === "status" ? statusSection
            : section.kind === "welcome" ? welcomeSection
            : songsSection
    }

    Component {
        id: heroSection

        HomeHero {
            width: parent ? parent.width : 0
            // .home-hero margin-bottom 44px: 24px here and the next tier
            // label's 20px.
            bottomPadding: 44 - 20
            onMenuRequested: (item, at) => section.menus.open(item, at.x, at.y, false)
            onTileMenuRequested: (row, item, at) => {
                App.home.prepareQuickTileMenu(row)
                const place = item.mapToItem(section.page, at.x, at.y)
                section.cardMenu.openAt(place.x, place.y)
            }
        }
    }

    Component {
        id: welcomeSection

        Column {
            HomeWelcomeCard {
                width: section.width
                onSearchRequested: section.searchRequested()
            }

            // .home-welcome: margin-bottom 8px, then the tier's gap.
            Item { width: 1; height: 8 + 32 }
        }
    }

    Component {
        id: statusSection

        HomeStatusSection {}
    }

    Component {
        id: mixesSection

        Column {
            // One for the whole row, so its cards move together.
            AmbientPhase {
                id: silkClock

                running: section.visible && sectionInView.inView && !Motion.reduced && Motion.windowShown
                held: Motion.ambientHeld
                // The cloth never comes round to its start: it reads `elapsed` alone.
                period: 60000
                stepInterval: Motion.ambientSlowStep
                resume: true
            }

            Shelf {
                id: mixes

                // Tall cards that share the width, as many as fit.
                readonly property int minimumCardWidth: 232
                readonly property int cardsInView:
                    Math.max(2, Math.floor((width + cardSpacing) / (minimumCardWidth + cardSpacing)))

                width: section.width
                title: section.title
                linkText: qsTr("See all ›")
                model: App.home.mixes
                cardsBuilt: section.cardsBuilt
                // The next card starts just past the page's gutter, so no edge of it shows.
                cardSpacing: Theme.contentGutter + 1
                cardWidth: (width - cardSpacing * (cardsInView - 1)) / cardsInView
                coverHeight: Math.round(cardWidth * 4 / 3)
                cardHeight: coverHeight
                onLinkClicked: App.home.seeAll("mixes")

                delegate: PictureCard {
                    id: mix

                    required property int index
                    required property bool empty
                    required label
                    required title
                    required subtitle
                    required property silkLook silk

                    picture: SilkPicture {
                        look: mix.silk
                        seconds: silkClock.elapsed / 1000
                    }
                    titleSize: 26
                    width: mixes.cardWidth
                    height: mixes.coverHeight
                    inset: 18
                    shaded: false
                    hasMenu: true
                    enabled: !mix.empty
                    opacity: mix.empty ? 0.72 : 1
                    Accessible.name: qsTr("Play %1").arg(mix.label === "" ? mix.title : mix.title + ", " + mix.label)
                    onClicked: App.home.playMix(mix.index)
                    onMenuRequested: at => {
                        App.home.prepareMixMenu(mix.index)
                        const place = mix.mapToItem(section.page, at.x, at.y)
                        section.cardMenu.openAt(place.x, place.y)
                    }
                }
            }

            Item { width: 1; height: 32 }
        }
    }

    Component {
        id: catalogSection

        Column {
            CatalogShelf {
                width: section.width
                title: section.title
                linkText: section.link ? qsTr("See all ›") : ""
                cards: section.cardModel
                cardsBuilt: section.cardsBuilt
                coversActive: section.coversActive
                pending: section.pending
                titlePending: section.pending && section.title === ""
                skeletonRound: section.pending ? section.key === "popular-artists"
                                               : section.cardModel?.leadsWithRound ?? false
                onLinkClicked: App.home.seeAll(section.key)
                onCardClicked: index => App.home.playCatalogCard(section.key, index)
                // The card's menu (openCatalogItemMenu); a song's is the song menu.
                onCardMenuRequested: (index, card, at, fromKeyboard) => {
                    if (!App.catalogItemMenu.prepare(section.cardModel, index))
                        return
                    const place = card.mapToItem(section.page, at.x, at.y)
                    section.itemMenu.openAt(place.x, place.y)
                    section.itemMenu.keyboardActive = fromKeyboard
                }
            }

            Item { width: 1; height: 32 }
        }
    }

    Component {
        id: worldCountriesSection

        TileSection {
            id: countries

            width: section.width
            bottomPadding: 32
            title: section.title
            linkText: section.link ? qsTr("See all ›") : ""
            rowLimit: section.categoryRows
            model: App.home.worldCountries
            pending: section.pending
            skeleton: CountryCardSkeletons {
                columns: countries.columns
                rowCount: section.categoryRows
            }
            onLinkClicked: App.home.seeAll(section.key)

            delegate: CountryCard {
                id: country

                visible: countries.shows(country.index)
                width: countries.tileWidth
                onClicked: App.home.openCountry(country.index)
            }
        }
    }

    // Home uses the same full lists as "See all". Build only the tiles that
    // fit the preview, including when the number of columns changes.
    component CategoryPreview: Loader {
        id: preview

        required property TileSection grid
        required property int index
        required property string title
        required property string tileObject
        required property color tileColor

        signal opened(int row)

        width: grid.tileWidth
        active: grid.shows(index) && !grid.pending
        visible: active

        sourceComponent: CategoryTile {
            title: preview.title
            tileObject: preview.tileObject
            tileColor: preview.tileColor
            onClicked: preview.opened(preview.index)
        }
    }

    Component {
        id: worldMoodsSection

        TileSection {
            id: moods

            width: section.width
            bottomPadding: 32
            title: section.title
            linkText: moods.hasMore ? qsTr("See all ›") : ""
            rowLimit: section.categoryRows
            model: App.home.worldMoods
            pending: section.pending
            onLinkClicked: App.home.seeAll(section.key)

            delegate: CategoryPreview {
                grid: moods
                onOpened: row => App.home.openMood(row)
            }
        }
    }

    Component {
        id: worldGenresSection

        TileSection {
            id: genres

            width: section.width
            bottomPadding: 32
            title: section.title
            linkText: genres.hasMore ? qsTr("See all ›") : ""
            rowLimit: section.categoryRows
            model: App.home.worldGenres
            pending: section.pending
            onLinkClicked: App.home.seeAll(section.key)

            delegate: CategoryPreview {
                grid: genres
                onOpened: row => App.home.openGenre(row)
            }
        }
    }

    Component {
        id: worldDecadesSection

        TileSection {
            id: decades

            width: section.width
            bottomPadding: 32
            title: section.title
            linkText: decades.hasMore ? qsTr("See all ›") : ""
            rowLimit: section.decadeCount / decades.columns
            model: App.home.worldDecades
            pending: section.pending
            onLinkClicked: App.home.seeAll(section.key)

            delegate: CategoryPreview {
                grid: decades
                onOpened: row => App.home.openDecade(row)
            }
        }
    }

    Component {
        id: chartsSection

        Column {
            Shelf {
                width: section.width
                title: section.title
                linkText: section.link ? qsTr("See all ›") : ""
                model: App.home.chartRow(section.key)
                cardsBuilt: section.cardsBuilt
                pending: section.pending
                cardWidth: 184
                cardHeight: 184

                onLinkClicked: App.home.seeAll(section.key)

                delegate: ChartCard {
                    id: chartCard

                    required property int index
                    required artSource
                    required name
                    required kindLabel

                    onClicked: App.home.openChart(section.key, chartCard.index)
                }
            }

            Item { width: 1; height: 32 }
        }
    }

    Component {
        id: songsSection

        Column {
            Shelf {
                width: section.width
                title: section.title
                linkText: section.link ? qsTr("See all ›") : ""
                model: section.shelfModel
                cardsBuilt: section.cardsBuilt
                pending: section.pending
                cardWidth: 184
                // Listen Again's cards carry when each song was played.
                cardHeight: cardWidth + 12 + 22 + 18 + (section.key === "listenAgain" ? 2 + 16 : 0)
                onLinkClicked: App.home.seeAll(section.key)

                delegate: TrackTile {
                    id: card

                    required property int index
                    required property string playedWhen

                    dateText: section.key === "listenAgain" ? playedWhen : ""

                    width: 184
                    coverActive: section.coversActive
                    onClicked: App.home.playSong(section.key, card.index)
                    onMenuRequested: (at, fromKeyboard) => {
                        App.home.prepareSongMenu(section.key, card.index)
                        section.menus.open(card, at.x, at.y, fromKeyboard)
                    }
                }
            }

            Item { width: 1; height: 32 }
        }
    }
}
