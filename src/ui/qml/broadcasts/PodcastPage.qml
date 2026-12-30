pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// One podcast (App.podcast): its cover and what it is about, a way to follow it, and its
// episodes. More of them load as the end comes near.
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

    // Below `button`, ending where it ends.
    function openPodcastMenu(button: Item) {
        podcastItems.clear()
        podcastItems.addItem("next", qsTr("Play next"), "play-next")
        podcastItems.addItem("queue", qsTr("Add to queue"), "queue-add")
        if (App.capabilities.downloadSongs)
            podcastItems.addItem("download", qsTr("Download"), "download", false, true)
        const start = Direction.place(button.width - podcastMenu.width, 0, button.width)
        const place = button.mapToItem(podcastMenu.parent, start, button.height + 6)
        podcastMenu.openAt(place.x, place.y)
    }

    function runPodcastAction(action: string) {
        switch (action) {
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

    PictureGround {
        id: picture

        anchors.fill: parent
        viewHeight: page.height
        scrolled: Math.max(0, list.scrolled)
        album: true
        artworkUrl: page.model.artworkUrl
        artworkId: page.model.artworkId
        pending: page.pending
    }

    ListView {
        id: list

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
        bottomMargin: 32
        keyNavigationEnabled: true
        currentIndex: -1
        preferredHighlightBegin: picture.barHeight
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
            laneTopMargin: picture.barHeight
            onPressedChanged: {
                if (pressed)
                    place.release()
            }
        }

        WheelScroll {
            flickable: list
            onScrolled: place.release()
        }

        header: Column {
            width: list.width

            PictureHeader {
                width: parent.width
                ground: picture
                kind: qsTr("PODCAST")
                title: page.model.title
                description: page.model.description
                byline: page.model.host
                info: page.model.info
                pending: page.pending
                canPlay: page.model.episodes.count > 0
                playing: page.model.playing
                started: page.model.goesOn
                showFollow: !page.pending && page.model.error === ""
                followed: page.model.followed
                followLabel: followed ? qsTr("Unfollow this podcast") : qsTr("Follow this podcast")
                showMenu: canPlay
                onBackClicked: App.navigator.back()
                onPlayClicked: page.model.toggle()
                onShuffleClicked: page.model.shuffle()
                onFollowClicked: page.model.toggleFollowed()
                onMenuClicked: button => page.openPodcastMenu(button)
            }

            Column {
                width: parent.width
                topPadding: 30
                bottomPadding: 8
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
            look: picture.look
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
