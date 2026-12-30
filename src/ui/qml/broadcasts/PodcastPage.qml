pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// One podcast (App.podcast): what it is about, a way to follow it, and its episodes
// in one box. More of them load as the end comes near.
Item {
    id: page

    readonly property PodcastViewModel model: App.podcast
    readonly property bool pending: model.loading && model.error === ""
    // How far before the end more episodes are asked for.
    readonly property int loadAhead: 600
    // The addresses of the episodes whose description shows in full, and of the one
    // whose menu was opened last.
    property list<string> openEpisodes: []
    property string menuEpisode: ""

    function toggleDescription(episode: string) {
        const isOpen = page.openEpisodes.includes(episode)
        page.openEpisodes = isOpen ? page.openEpisodes.filter(other => other !== episode)
                                   : [...page.openEpisodes, episode]
    }

    function openPodcastMenu(at: point) {
        podcastItems.clear()
        podcastItems.addItem("shuffle", qsTr("Shuffle"), "shuffle")
        podcastItems.addItem("next", qsTr("Play next"), "play-next")
        podcastItems.addItem("queue", qsTr("Add to queue"), "queue-add")
        if (App.capabilities.downloadSongs)
            podcastItems.addItem("download", qsTr("Download"), "download", false, true)
        podcastMenu.openAt(at.x + (Direction.mirrored ? 20 : -20), at.y + 4)
    }

    function runPodcastAction(action: string) {
        switch (action) {
        case "shuffle":
            page.model.shuffle()
            break
        case "next":
            page.model.playNext()
            break
        case "queue":
            page.model.addToQueue()
            break
        case "download":
            page.model.download()
            break
        }
    }

    Connections {
        target: App.trackMenu

        function onDescriptionToggled() {
            page.toggleDescription(page.menuEpisode)
        }
    }

    ScrollMemory {
        target: list
    }

    StartPlace {
        id: place

        flickable: list
    }

    // Another podcast opens at its top, held there while its header takes its size;
    // Back leaves the place to ScrollMemory.
    Connections {
        target: App.navigator

        function onCurrentChanged() {
            if (App.navigator.returning)
                place.release()
            else
                place.start(0)
        }
    }

    Component.onCompleted: {
        if (!App.navigator.returning)
            place.start(0)
    }

    ListView {
        id: list

        readonly property real headerHeight: headerItem?.height ?? 0
        readonly property real footerHeight: footerItem?.height ?? 0
        readonly property real rowsHeight: contentHeight - headerHeight - footerHeight
        readonly property real scrolled: contentY - originY
        readonly property bool nearEnd: count > 0 && contentHeight - scrolled < height + page.loadAhead

        function checkEnd() {
            if (list.nearEnd)
                page.model.loadMore()
        }

        function turnOrder() {
            place.start(list.scrolled)
            page.model.turnOrder()
        }

        x: Direction.place(Theme.contentGutter, width, page.width)
        width: page.width - 2 * Theme.contentGutter - Theme.contentScrollLane
        height: page.height
        boundsBehavior: Flickable.StopAtBounds
        // Rows go on a little above the view, where the page's bar still blurs them.
        displayMarginBeginning: Theme.titleBarHeight
        bottomMargin: 32
        keyNavigationEnabled: true
        currentIndex: -1
        preferredHighlightBegin: Theme.pageBarHeight
        preferredHighlightEnd: height
        highlightRangeMode: ListView.ApplyRange
        model: page.model.episodes

        Keys.onPressed: event => {
            place.release()
            event.accepted = false
        }
        // Later, as neither is a moment to add rows in.
        onNearEndChanged: Qt.callLater(list.checkEnd)
        onContentHeightChanged: Qt.callLater(list.checkEnd)

        AppScrollBar.vertical: AppScrollBar {
            parent: page
            x: Direction.place(page.width - width, width, page.width)
            height: page.height
            laneTopMargin: Theme.pageBarHeight
            onPressedChanged: {
                if (pressed)
                    place.release()
            }
        }

        WheelScroll {
            flickable: list
            onScrolled: place.release()
        }

        // One box behind all the rows.
        Item {
            parent: list.contentItem
            z: -1
            y: list.originY + list.headerHeight
            width: list.width
            height: list.rowsHeight
            visible: list.count > 0

            BoxShadow {
                anchors.fill: parent
                layers: Theme.shadow
                radius: 12
            }

            Rectangle {
                anchors.fill: parent
                radius: 12
                color: Theme.surface
                border.width: 1
                border.color: Theme.stroke
            }
        }

        header: Column {
            width: list.width
            topPadding: 2

            CollectionHeader {
                width: parent.width
                backLabel: qsTr("Back")
                eyebrow: qsTr("PODCAST")
                title: page.model.title
                description: page.model.description
                byline: page.model.host
                info: page.model.info
                artworkUrl: page.model.artworkUrl
                artworkId: page.model.artworkId
                pending: page.pending
                canPlay: page.model.episodes.count > 0
                playing: page.model.playing
                started: page.model.goesOn
                showShuffle: false
                showViewSwitch: false
                showPodcastFollow: !page.pending && page.model.error === ""
                followed: page.model.followed
                onBackClicked: App.navigator.back()
                onPlayClicked: page.model.toggle()
                onFollowClicked: page.model.toggleFollowed()
                onMenuClicked: at => page.openPodcastMenu(mapToItem(page, at.x, at.y))
            }

            Column {
                width: parent.width
                topPadding: 4
                bottomPadding: 14
                visible: page.pending || page.model.episodes.count > 0

                SectionHeader {
                    readonly property string order: page.model.oldestFirst ? qsTr("Oldest first") : qsTr("Newest first")

                    width: parent.width
                    title: qsTr("Episodes")
                    linkText: page.model.canTurn ? order : ""
                    linkFont: Theme.episodeLabel
                    onLinkClicked: list.turnOrder()
                }
            }

            EpisodeRowsSkeleton {
                width: parent.width
                visible: page.pending || (page.model.loadingMore && list.count === 0)
            }

            ErrorState {
                width: parent.width
                visible: page.model.error !== ""
                title: page.model.error
                onActionClicked: page.model.retry()
            }

            EmptyState {
                width: parent.width
                visible: !page.pending && page.model.error === "" && !page.model.loadingMore && list.count === 0
                iconName: "nav-podcasts"
                text: qsTr("No episodes here yet.")
            }
        }

        footer: Column {
            width: list.width
            topPadding: list.count > 0 && (page.model.loadingMore || page.model.moreFailed) ? 14 : 0

            EpisodeRowsSkeleton {
                width: parent.width
                visible: list.count > 0 && page.model.loadingMore
                rowCount: 2
            }

            ErrorState {
                width: parent.width
                visible: page.model.moreFailed
                title: qsTr("More episodes could not be loaded.")
                onActionClicked: page.model.retry()
            }
        }

        delegate: EpisodeRow {
            id: episode

            required property int index

            width: list.width
            open: page.openEpisodes.includes(remoteUrl)
            roundTop: index === 0
            roundBottom: index === list.count - 1
            onActiveFocusChanged: {
                if (activeFocus)
                    list.currentIndex = index
            }
            onClicked: page.model.toggleEpisode(index)
            onMenuRequested: (at, fromKeyboard) => {
                page.menuEpisode = remoteUrl
                page.model.prepareEpisodeMenu(index, open)
                episodeMenus.open(episode, at.x, at.y, fromKeyboard)
            }
        }
    }

    MenuItemListModel {
        id: podcastItems
    }

    ActionMenu {
        id: podcastMenu

        items: podcastItems
        onTriggered: itemId => page.runPodcastAction(itemId)
    }

    TrackMenus {
        id: episodeMenus
    }
}
