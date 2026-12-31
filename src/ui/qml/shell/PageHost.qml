pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Shows the page of the current route inside the content scroller. A page
// opened fresh starts at the top and rises 10px into place as it fades in
// (router.ts enterPage: 280 ms); a page returned to with Back keeps no
// animation and gets its scroll position back.
Item {
    id: host

    // The free strip over the page, which only the bar reaches into.
    property int titleStrip: 0
    // What the window's own buttons, or the side panel, cover of the bars' end.
    property real coveredEnd: 0
    // Where the bars' buttons are in the window.
    property var pageBarControls: []
    property var libraryBarControls: []
    property var pictureBarControls: []
    property var searchBarControls: []

    // The buttons on the title strip take clicks; the rest of it drags the window.
    function keepClickable() {
        App.windowChrome.setStripControls(host.pageBarControls.concat(host.libraryBarControls, host.pictureBarControls,
                                                                       host.searchBarControls))
    }

    // Only the selected loader participates in layout and focus restoration.
    readonly property Loader content: loaderOfRoute()

    Connections {
        target: App

        function onSourceChanged() {
            home.invalidate()
            browse.invalidate()
            settings.invalidate()
            offline.invalidate()
            library.invalidate()
        }
    }

    // Pages that scroll themselves (long lists) fill the panel; they keep
    // and restore their own position (ScrollMemory).
    function scrollsItself(kind: int): bool {
        return kind === Route.Library || kind === Route.Offline || kind === Route.Stations || host.showsPodcasts()
            || (kind === Route.Collection && !host.showsArtist())
            || host.showsCatalog()
    }

    // Asked of the route itself, never of another binding: one that has not caught up with a
    // new route yet would have the wrong page built, only to be thrown away.
    function loaderOfRoute(): Loader {
        switch (App.navigator.currentKind) {
        case Route.Home: return home
        case Route.Browse: return browse
        case Route.Settings: return settings
        case Route.Offline: return offline
        case Route.Library: return library
        default: return host.secondaryPage() !== "" ? secondary : detail
        }
    }

    // The file of a page that has one of its own, empty for the others.
    function secondaryPage(): string {
        switch (App.navigator.currentKind) {
        case Route.Podcasts: return "../broadcasts/PodcastsPage.qml"
        case Route.NewEpisodes: return "../broadcasts/NewEpisodesPage.qml"
        case Route.FollowedPodcasts: return "../broadcasts/FollowedPodcastsPage.qml"
        case Route.PodcastTopic: return "../broadcasts/PodcastTopicPage.qml"
        case Route.Podcast: return "../broadcasts/PodcastPage.qml"
        case Route.Stations: return "../broadcasts/StationsPage.qml"
        case Route.Charts: return "../catalog/ChartsPage.qml"
        case Route.AroundTheWorld: return "../world/AroundTheWorldPage.qml"
        case Route.Country: return "../world/CountryPage.qml"
        case Route.Collection: return host.showsArtist() ? "" : "../library/CollectionPage.qml"
        default: return host.showsCatalog() ? "../catalog/CatalogPage.qml" : ""
        }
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
            || kind === Route.Shelf || kind === Route.ArtistSection || kind === Route.Uploads
            || kind === Route.Shared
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
        focusReturn.stop()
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
            if (!item || !App.focusPlace.hasKeyboardFocus(item) || !host.content.item)
                return
            const index = App.focusPlace.indexOf(host.content, item)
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
            const target = App.focusPlace.find(host.content, App.navigator.currentFocusName,
                                               App.navigator.currentFocusIndex)
            if (target)
                target.forceActiveFocus(Qt.TabFocusReason)
        }
    }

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
        y: -host.titleStrip
        width: parent.width
        backdrop: scroller
        reservedEnd: host.coveredEnd
        onControlsMoved: places => {
            host.pageBarControls = places
            host.keepClickable()
        }
    }

    // The Library's pages have a bar of their own, always there.
    LibraryBar {
        z: 1
        y: -host.titleStrip
        width: parent.width
        backdrop: scroller
        reservedEnd: host.coveredEnd
        onControlsMoved: places => {
            host.libraryBarControls = places
            host.keepClickable()
        }
    }

    PictureBar {
        z: 1
        width: parent.width
        reservedEnd: host.coveredEnd
        onControlsMoved: places => {
            host.pictureBarControls = places
            host.keepClickable()
        }
    }

    // Browse has its search box there.
    SearchBar {
        z: 1
        y: -host.titleStrip
        width: parent.width
        backdrop: scroller
        reservedEnd: host.coveredEnd
        onControlsMoved: places => {
            host.searchBarControls = places
            host.keepClickable()
        }
        onStartedOver: {
            if (visible)
                scroller.contentY = 0
        }
    }

    // Clipped here and not by the scroller or its lists: the bar blurs what has left them too.
    Item {
        anchors.fill: parent
        clip: true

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
                laneTopMargin: {
                    const ground = PageHeadings.ground as PictureGround
                    if (ground !== null)
                        return ground.barHeight
                    return PageHeadings.current !== null ? Theme.pageBarHeight : PageHeadings.searchBarHeight
                }
            }

            WheelScroll { flickable: scroller }

            readonly property real pageHeight: host.content.implicitHeight
            onPageHeightChanged: {
                if (pageHeight > settledHeight) {
                    shrink.stop()
                    settledHeight = pageHeight
                } else {
                    shrink.restart()
                }
            }

            Timer {
                id: shrink

                interval: 50
                onTriggered: scroller.settledHeight = scroller.pageHeight
            }

            Item {
                id: page

                width: scroller.width
                height: scroller.pageScrollsItself ? scroller.height : Math.max(scroller.height, scroller.settledHeight)
                transform: Translate { id: rise }

                PageSlot {
                    id: home

                    width: parent.width
                    height: implicitHeight
                    selected: host.content === home
                    source: "../home/HomePage.qml"
                }

                PageSlot {
                    id: browse

                    width: parent.width
                    height: implicitHeight
                    selected: host.content === browse
                    source: "../search/BrowsePage.qml"
                }

                PageSlot {
                    id: settings

                    width: parent.width
                    height: implicitHeight
                    selected: host.content === settings
                    source: "../settings/SettingsPage.qml"
                }

                PageSlot {
                    id: offline

                    width: parent.width
                    height: parent.height
                    selected: host.content === offline
                    source: "../downloads/OfflinePage.qml"
                }

                PageSlot {
                    id: library

                    width: parent.width
                    height: parent.height
                    selected: host.content === library
                    source: "../library/LibraryPage.qml"
                }

                // Unparameterized pages only need their file when visited.
                Loader {
                    id: secondary

                    width: parent.width
                    height: scroller.pageScrollsItself ? parent.height : implicitHeight
                    source: host.secondaryPage()
                }

                Loader {
                    id: detail

                    width: parent.width
                    height: scroller.pageScrollsItself ? parent.height : implicitHeight
                    sourceComponent: {
                        if (host.loaderOfRoute() !== detail)
                            return null
                        switch (App.navigator.currentKind) {
                        case Route.Moods: return moodsPage
                        case Route.Genres: return genresPage
                        case Route.Decades: return decadesPage
                        case Route.PodcastTopics: return podcastTopicsPage
                        case Route.Collection: return artistPage
                        }
                        return host.showsCatalogArtist() ? catalogArtistPage : placeholderPage
                    }
                }
            }
        }
    }

    Component {
        id: moodsPage

        MoodsPage {
            onOpened: index => App.home.openMood(index)
        }
    }

    Component {
        id: genresPage

        MusicCategoriesPage {
            title: qsTr("Genres")
            categories: App.home.worldGenres
            notLoadedText: qsTr("The genres didn't load")
            kindIcon: "nav-songs"
            onRetryRequested: App.home.retryCatalog()
            onOpened: index => App.home.openGenre(index)
        }
    }

    Component {
        id: decadesPage

        MusicCategoriesPage {
            title: qsTr("Decades")
            categories: App.home.worldDecades
            notLoadedText: qsTr("The decades didn't load")
            kindIcon: "nav-clock"
            onRetryRequested: App.home.retryCatalog()
            onOpened: index => App.home.openDecade(index)
        }
    }

    Component {
        id: podcastTopicsPage

        MusicCategoriesPage {
            title: qsTr("Topics")
            categories: App.podcasts.topics
            pending: App.podcasts.loading
            notLoadedText: qsTr("The topics didn't load")
            kindIcon: "nav-podcasts"
            onRetryRequested: App.podcasts.refresh()
            onOpened: index => App.podcasts.openTopic(index)
        }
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
