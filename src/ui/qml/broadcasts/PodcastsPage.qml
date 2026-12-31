pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Podcasts (App.podcasts): what to go on with, what is new in the podcasts the
// listener follows, those podcasts, the topics, and the popular ones. A search by name
// takes the place of all of it.
Item {
    id: page

    // A new episode takes this much room at least, in up to three columns.
    readonly property int leastEpisodeWidth: 260

    function openEpisodeMenu(episodes: EpisodeListModel, index: int, card: Item, at: point, fromKeyboard: bool) {
        App.podcasts.prepareEpisodeMenu(episodes, index)
        episodeMenus.open(card, at.x, at.y, fromKeyboard)
    }

    Connections {
        target: App.podcasts

        function onFoundChanged() {
            shows.keepPlace()
            arrival.begin()
        }
    }

    BroadcastArrival {
        id: arrival
    }

    Binding {
        target: App.podcasts
        property: "columns"
        value: shows.columns
        restoreMode: Binding.RestoreNone
    }

    BroadcastGrid {
        id: shows

        anchors.fill: parent
        rowGap: 22
        pending: App.podcasts.loading
        model: App.podcasts.found

        header: Column {
            id: header

            readonly property bool browsing: !App.podcasts.searching
            readonly property bool hasOwn: leads.visible || latest.visible || followed.visible

            width: shows.contentWidth
            topPadding: 16

            Item {
                width: parent.width
                height: head.height

                PodcastsHead {
                    id: head

                    width: parent.width
                }

                PageHeading {
                    id: heading

                    title: qsTr("Podcasts")
                    canPlay: header.browsing && App.podcasts.leads.count > 0
                    playing: App.podcasts.leadPlaying
                    started: App.podcasts.leadStarted
                    onPlayClicked: App.podcasts.toggleLead()
                    tools: RoundAction {
                        iconName: "browse"
                        toolTip: qsTr("Search podcasts")
                        Accessible.name: qsTr("Search podcasts")
                        onClicked: {
                            heading.scrollToTop()
                            head.focusSearch()
                        }
                    }
                }
            }

            Item {
                width: 1
                height: 26
            }

            Column {
                width: parent.width
                visible: header.browsing

                LeadEpisodes {
                    id: leads

                    width: parent.width
                    onMenuRequested: (index, card, at, fromKeyboard) =>
                        page.openEpisodeMenu(App.podcasts.leads, index, card, at, fromKeyboard)
                }

                PodcastSection {
                    id: latest

                    width: parent.width
                    visible: App.podcasts.latest.count > 0
                    title: qsTr("New episodes")
                    hasMore: App.podcasts.hasMoreLatest
                    onAllRequested: App.podcasts.openLatest()

                    Grid {
                        id: latestCards

                        width: parent.width
                        columns: Math.max(1, Math.min(3, Math.floor((width + columnSpacing)
                            / (page.leastEpisodeWidth + columnSpacing))))
                        columnSpacing: 32

                        Repeater {
                            model: App.podcasts.latest

                            EpisodeCard {
                                id: episode

                                required property int index

                                width: (latestCards.width - latestCards.columnSpacing * (latestCards.columns - 1))
                                    / latestCards.columns
                                onClicked: App.podcasts.toggleEpisode(App.podcasts.latest, episode.index)
                                onMenuRequested: (at, fromKeyboard) =>
                                    page.openEpisodeMenu(App.podcasts.latest, episode.index, episode, at, fromKeyboard)
                            }
                        }
                    }
                }

                PodcastSection {
                    id: followed

                    width: parent.width
                    visible: App.podcasts.followed.count > 0
                    title: qsTr("Your shows")
                    hasMore: App.podcasts.hasMoreFollowed
                    onAllRequested: App.podcasts.openFollowed()

                    Row {
                        spacing: shows.columnGap

                        Repeater {
                            model: App.podcasts.followed

                            Card {
                                id: show

                                required property int index
                                required title
                                required subtitle
                                required artworkUrl
                                required artworkId

                                width: shows.cardWidth
                                onClicked: App.podcasts.openPodcast(App.podcasts.followed, show.index)
                                onMenuRequested: (at, fromKeyboard) =>
                                    podcastMenus.open(App.podcasts.followed, show.index, show, at, fromKeyboard)
                            }
                        }
                    }
                }

                PodcastSection {
                    id: topics

                    width: parent.width
                    visible: App.podcasts.topics.count > 0
                    topPadding: header.hasOwn ? 32 : 0
                    title: qsTr("Browse by topic")
                    hasMore: tiles.hasMore
                    onAllRequested: App.podcasts.openTopics()

                    TileGrid {
                        id: tiles

                        width: parent.width
                        rowLimit: 2
                        model: App.podcasts.topics

                        delegate: CategoryTile {
                            id: topic

                            required property int index

                            visible: tiles.shows(topic.index)
                            width: tiles.tileWidth
                            onClicked: App.podcasts.openTopic(topic.index)
                        }
                    }
                }

                PodcastSection {
                    width: parent.width
                    visible: App.podcasts.found.count > 0
                    topPadding: header.hasOwn || topics.visible ? 32 : 0
                    bottomPadding: 14
                    title: qsTr("Popular")
                }
            }

            SkeletonGrid {
                width: parent.width
                visible: App.podcasts.loading
                minimumCardWidth: shows.minimumCardWidth
                columnGap: shows.columnGap
                rowGap: shows.rowGap
                rowCount: 2
            }

            EmptyState {
                width: parent.width
                visible: App.podcasts.error !== ""
                iconName: "nav-podcasts"
                text: App.podcasts.error
                actionText: App.podcasts.canRetry ? qsTr("Try again") : ""
                onActionClicked: App.podcasts.refresh()
            }
        }

        delegate: PodcastCell {
            id: popular

            grid: shows
            opacity: arrival.progress
            rise: arrival.rise
            onClicked: App.podcasts.openPodcast(App.podcasts.found, index)
            onMenuRequested: (at, fromKeyboard) =>
                podcastMenus.open(App.podcasts.found, index, popular, at, fromKeyboard)
        }
    }

    TrackMenus {
        id: episodeMenus
    }

    PodcastMenus {
        id: podcastMenus
    }
}
