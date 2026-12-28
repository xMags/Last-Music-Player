pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Shows the page of the current route inside the content scroller. A page
// opened fresh starts at the top and rises 10px into place as it fades in
// (router.ts enterPage: 280 ms); a page returned to with Back keeps no
// animation and gets its scroll position back.
Item {
    id: host

    // Pages that scroll themselves (long lists) fill the panel; they keep
    // and restore their own position (ScrollMemory).
    function scrollsItself(kind: int): bool {
        return kind === Route.Library || kind === Route.Offline || kind === Route.Stations || host.showsPodcasts()
            || (kind === Route.Collection && !host.showsArtist())
            || host.showsCatalog()
    }

    function showsPodcasts(): bool {
        const kind = App.navigator.currentKind
        return kind === Route.Podcasts || kind === Route.NewEpisodes || kind === Route.FollowedPodcasts
            || kind === Route.PodcastTopic || kind === Route.Podcast
    }

    // The catalogue's album, playlist, chart and shelf pages (App.catalogPage).
    function showsCatalog(): bool {
        const kind = App.navigator.currentKind
        if (kind === Route.CatalogDetail) {
            const type = App.navigator.current.param("type")
            return type === "album" || type === "playlist"
        }
        return kind === Route.SourceAlbum || kind === Route.ExternalPlaylist || kind === Route.Chart
            || kind === Route.Shelf || kind === Route.ArtistSection || kind === Route.Shared
    }

    // The catalogue's artist page (App.catalogArtist).
    function showsCatalogArtist(): bool {
        const kind = App.navigator.currentKind
        return kind === Route.SourceArtist
            || (kind === Route.CatalogDetail && App.navigator.current.param("type") === "artist")
    }

    // A Collection route of an artist shows the artist page.
    function showsArtist(): bool {
        return App.navigator.currentKind === Route.Collection && App.navigator.current.param("kind") === "artist"
    }

    function showCurrent() {
        const ownScroll = host.scrollsItself(App.navigator.currentKind)
        scroller.contentY = App.navigator.returning && !ownScroll ? App.navigator.returnScrollOffset : 0
        if (!App.navigator.returning && !Motion.reduced)
            enter.restart()
        if (App.navigator.returning && App.navigator.currentFocusName !== "")
            focusReturn.restart()
    }

    // Keeps which control has keyboard focus in the page's history entry.
    Connections {
        target: host.Window.window

        function onActiveFocusItemChanged() {
            const item = host.Window.activeFocusItem
            if (!item || !App.focusPlace.hasKeyboardFocus(item) || !content.item)
                return
            const index = App.focusPlace.indexOf(content, item)
            if (index >= 0)
                App.navigator.setCurrentFocus(App.focusPlace.nameOf(item), index)
        }
    }

    // Back: once the page and its scroll position are back, the control that
    // had keyboard focus gets it again (view-place.ts).
    Timer {
        id: focusReturn

        interval: 120
        onTriggered: {
            const target = App.focusPlace.find(content, App.navigator.currentFocusName,
                                               App.navigator.currentFocusIndex)
            if (target)
                target.forceActiveFocus(Qt.TabFocusReason)
        }
    }

    clip: true

    Connections {
        target: App.navigator

        // The history entry keeps how far its page is scrolled, read as the
        // page is left: once the route has changed, a move of the scroller
        // (the next page taking its height) is no longer this entry's.
        function onLeaving() {
            if (!scroller.pageScrollsItself)
                App.navigator.setCurrentScrollOffset(scroller.contentY)
        }

        function onCurrentChanged() {
            host.showCurrent()
        }
    }

    // Before the page, so Tab reaches it first, and drawn over it.
    PageBar {
        z: 1
        width: parent.width
        backdrop: scroller
    }

    Flickable {
        id: scroller

        // Found by name for review grabs (main.cpp --scroll).
        objectName: "pageScroller"

        anchors.fill: parent
        readonly property bool pageScrollsItself: host.scrollsItself(App.navigator.currentKind)
        // The page's height. A taller page counts at once, a shorter one only
        // when it stays so: while rows take the place of their placeholders
        // the page is short for a moment, and the scroller would lose its place.
        property real settledHeight: 0

        contentWidth: width
        contentHeight: page.height
        interactive: !pageScrollsItself
        boundsBehavior: Flickable.StopAtBounds

        AppScrollBar.vertical: AppScrollBar {
            visible: !scroller.pageScrollsItself && size < 1
            laneTopMargin: PageHeadings.current !== null ? Theme.pageBarHeight : Theme.radius2xl
        }

        WheelScroll { flickable: scroller }

        Timer {
            id: shrink

            interval: 50
            onTriggered: scroller.settledHeight = content.implicitHeight
        }

        Item {
            id: page

            width: scroller.width
            height: scroller.pageScrollsItself ? scroller.height : Math.max(scroller.height, scroller.settledHeight)
            transform: Translate { id: rise }

            // The page of the current route; routes whose page a later part
            // of the work builds show its title.
            Loader {
                id: content

                width: parent.width
                height: scroller.pageScrollsItself ? parent.height : implicitHeight
                onImplicitHeightChanged: {
                    if (content.implicitHeight > scroller.settledHeight)
                        scroller.settledHeight = content.implicitHeight
                    else
                        shrink.restart()
                }
                sourceComponent: App.navigator.currentKind === Route.Home ? homePage
                    : App.navigator.currentKind === Route.Browse ? browsePage
                    : App.navigator.currentKind === Route.Settings ? settingsPage
                    : App.navigator.currentKind === Route.Addons ? addonsPage
                    : App.navigator.currentKind === Route.Library ? libraryPage
                    : App.navigator.currentKind === Route.Offline ? offlinePage
                    : App.navigator.currentKind === Route.Podcasts ? podcastsPage
                    : App.navigator.currentKind === Route.NewEpisodes ? newEpisodesPage
                    : App.navigator.currentKind === Route.FollowedPodcasts ? followedPodcastsPage
                    : App.navigator.currentKind === Route.PodcastTopics ? podcastTopicsPage
                    : App.navigator.currentKind === Route.PodcastTopic ? podcastTopicPage
                    : App.navigator.currentKind === Route.Podcast ? podcastPage
                    : App.navigator.currentKind === Route.Stations ? stationsPage
                    : App.navigator.currentKind === Route.Charts ? chartsPage
                    : App.navigator.currentKind === Route.AroundTheWorld ? aroundTheWorldPage
                    : App.navigator.currentKind === Route.Country ? countryPage
                    : App.navigator.currentKind === Route.Moods ? moodsPage
                    : App.navigator.currentKind === Route.Genres ? genresPage
                    : App.navigator.currentKind === Route.Decades ? decadesPage
                    : App.navigator.currentKind === Route.Collection ? (host.showsArtist() ? artistPage : collectionPage)
                    : host.showsCatalog() ? catalogPage
                    : host.showsCatalogArtist() ? catalogArtistPage
                    : placeholderPage
            }
        }
    }

    Component {
        id: settingsPage

        SettingsPage {}
    }

    Component {
        id: addonsPage

        AddonsPage {}
    }

    Component {
        id: browsePage

        BrowsePage {}
    }

    Component {
        id: homePage

        HomePage {}
    }

    Component {
        id: chartsPage

        ChartsPage {}
    }

    Component {
        id: aroundTheWorldPage

        AroundTheWorldPage {}
    }

    Component {
        id: countryPage

        CountryPage {}
    }

    Component {
        id: moodsPage

        MusicCategoriesPage {
            title: qsTr("Moods")
            categories: App.home.worldMoods
            onOpened: index => App.home.openMood(index)
        }
    }

    Component {
        id: genresPage

        MusicCategoriesPage {
            title: qsTr("Genres")
            categories: App.home.worldGenres
            onOpened: index => App.home.openGenre(index)
        }
    }

    Component {
        id: decadesPage

        MusicCategoriesPage {
            title: qsTr("Decades")
            categories: App.home.worldDecades
            onOpened: index => App.home.openDecade(index)
        }
    }

    Component {
        id: podcastsPage

        PodcastsPage {}
    }

    Component {
        id: newEpisodesPage

        NewEpisodesPage {}
    }

    Component {
        id: followedPodcastsPage

        FollowedPodcastsPage {}
    }

    Component {
        id: podcastTopicsPage

        MusicCategoriesPage {
            title: qsTr("Topics")
            categories: App.podcasts.topics
            pending: App.podcasts.loading
            onOpened: index => App.podcasts.openTopic(index)
        }
    }

    Component {
        id: podcastTopicPage

        PodcastTopicPage {}
    }

    Component {
        id: podcastPage

        PodcastPage {}
    }

    Component {
        id: stationsPage

        StationsPage {}
    }

    Component {
        id: offlinePage

        OfflinePage {}
    }

    Component {
        id: libraryPage

        LibraryPage {}
    }

    Component {
        id: collectionPage

        CollectionPage {}
    }

    Component {
        id: catalogPage

        CatalogPage {}
    }

    Component {
        id: catalogArtistPage

        ArtistPage {
            model: App.catalogArtist
        }
    }

    Component {
        id: artistPage

        ArtistPage {}
    }

    Component {
        id: placeholderPage

        PlaceholderPage {
            title: App.navigator.currentTitle
        }
    }

    ParallelAnimation {
        id: enter

        NumberAnimation { target: page; property: "opacity"; from: 0; to: 1; duration: Motion.page; easing: Motion.water }
        NumberAnimation { target: rise; property: "y"; from: 10; to: 0; duration: Motion.page; easing: Motion.water }
    }
}
