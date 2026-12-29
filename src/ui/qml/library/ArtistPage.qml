pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// An artist page with two sources: the local library (App.localArtist) and
// the catalogue (App.catalogArtist). The collection header with a round
// picture, Play, Shuffle and Follow; the top songs (five, then all with
// "Show all"); then the library's album shelf, or the catalogue's sections
// (latest release, albums, singles and EPs, similar artists) with "See all".
// It scrolls in the content panel like any other page.
Item {
    id: page

    // App.localArtist or App.catalogArtist; their properties are named alike.
    property var model: App.localArtist
    readonly property bool catalogue: page.model === App.catalogArtist
    // The page is on its way, and placeholders stand for its parts.
    readonly property bool pending: page.catalogue && page.model.loading
    // Top songs shown until "Show all".
    readonly property int shownSongs: 5
    readonly property real gutter: Theme.contentGutter
    // The right side also keeps the scrollbar lane (scrollbar-gutter: stable).
    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane

    implicitHeight: content.implicitHeight

    Column {
        id: content

        x: Direction.place(page.gutter, width, page.width)
        width: page.width - (page.gutter + page.rightGutter)
        bottomPadding: 40
        spacing: 0

        CatalogArtistHero {
            width: parent.width
            visible: page.catalogue
            model: page.catalogue ? page.model : App.catalogArtist
            onBackClicked: App.navigator.back()
        }

        CollectionHeader {
            width: parent.width
            visible: !page.catalogue
            backLabel: page.catalogue ? qsTr("Back") : qsTr("All artists")
            eyebrow: qsTr("ARTIST")
            title: page.model.name
            info: page.model.info
            description: page.catalogue ? page.model.description : ""
            canPlay: page.model.topSongs.count > 0
            showMenu: false
            showViewSwitch: false
            roundCover: true
            coverStyle: "image"
            artworkUrl: page.model.artworkUrl
            artworkId: page.model.artworkId
            onBackClicked: App.navigator.back()
            onPlayClicked: page.model.play()
            onShuffleClicked: page.model.shuffle()
            showShare: page.catalogue && App.share.available && page.model.canShare
            onShareClicked: page.model.share()
            showFollow: page.model.canFollow
            followed: page.model.followed
            followBusy: page.model.followBusy
            onFollowClicked: page.model.toggleFollow()
        }

        ErrorState {
            width: parent.width
            visible: page.catalogue && page.model.error !== ""
            title: page.catalogue ? page.model.error : ""
            onActionClicked: page.model.retry()
        }

        SectionHeader {
            width: parent.width
            visible: page.pending || page.model.topSongs.count > 0
            title: qsTr("Top songs")
            pill: page.catalogue ? qsTr("Trending") : ""
            linkText: page.model.hasMore ? (page.model.showingAll ? qsTr("Show less") : qsTr("Show all")) : ""
            onLinkClicked: page.model.showingAll = !page.model.showingAll
        }

        Item {
            width: 1
            height: 8
            visible: page.pending || page.model.topSongs.count > 0
        }

        SkeletonRows {
            width: parent.width
            visible: page.pending
            rows: page.shownSongs
        }

        Rectangle {
            width: parent.width
            visible: page.model.topSongs.count > 0
            height: songs.implicitHeight
            radius: 12
            color: Theme.surface
            border.width: 1
            border.color: Theme.stroke

            // The first and last rows round their own corners (TrackRow).
            Column {
                id: songs

                width: parent.width

                Repeater {
                    model: page.model.topSongs

                    TrackRow {
                        id: row

                        required property int index

                        width: songs.width
                        roundTop: row.index === 0
                        roundBottom: row.index === page.model.topSongs.count - 1
                        onClicked: page.model.playSong(row.index)
                        onLikeRequested: page.model.likeSong(row.index)
                        onMenuRequested: (at, fromKeyboard) => {
                            page.model.prepareSongMenu(row.index)
                            menus.open(row, at.x, at.y, fromKeyboard)
                        }
                    }
                }
            }
        }

        Item {
            width: 1
            height: 32
            visible: page.pending || page.model.topSongs.count > 0
        }

        // The albums while they are still coming, or why they are not here.
        Column {
            width: parent.width
            visible: page.pending || (page.catalogue && page.model.releasesState !== "")

            Shelf {
                width: parent.width
                visible: page.pending || (page.catalogue && page.model.releasesState === "loading")
                title: qsTr("Albums")
                pending: visible
            }

            SectionHeader {
                width: parent.width
                visible: albumsFailed.visible
                title: qsTr("Albums")
            }

            Row {
                id: albumsFailed

                anchors.left: parent.left
                visible: page.catalogue && page.model.releasesState === "failed"
                topPadding: 12
                spacing: 12

                AppText {
                    anchors.verticalCenter: retryAlbums.verticalCenter
                    text: qsTr("Albums aren't loading right now.")
                    font: Theme.body
                    color: Theme.fgSecondary
                }

                AppButton {
                    id: retryAlbums

                    text: qsTr("Try again")
                    onClicked: page.model.retry()
                }
            }

            Item { width: 1; height: 32 }
        }

        // The catalogue's sections.
        Repeater {
            model: page.catalogue ? page.model.sections : null

            Column {
                id: section

                required property string key
                required property string title
                required property string pill
                required property bool link
                // This section's turn in the staged build (0 until it has one).
                property int ticket: 0
                property bool cardsBuilt: false

                // Built once, then kept; near view counts only once the page
                // has placed the section (see HomeSection).
                Binding on cardsBuilt {
                    when: (section.y > 0 && sectionInView.inView)
                        || (section.ticket > 0 && stage.served >= section.ticket)
                    value: true
                    restoreMode: Binding.RestoreNone
                }

                Component.onCompleted: section.ticket = stage.take()

                width: content.width
                // Not drawn while it lies wholly outside the visible part of the page.
                opacity: sectionInView.inView ? 1 : 0

                InViewWatch {
                    id: sectionInView

                    target: section
                }

                Shelf {
                    id: sectionShelf

                    width: parent.width
                    title: section.title
                    pill: section.pill
                    opensAll: section.link
                    model: App.catalogArtist.sectionCards(section.key)
                    cardsBuilt: section.cardsBuilt
                    skeletonRound: App.catalogArtist.sectionCards(section.key).leadsWithRound
                    onAllRequested: App.catalogArtist.seeAllSection(section.key)

                    delegate: Card {
                        id: sectionCard

                        required property int index
                        required title
                        required subtitle
                        required artworkUrl
                        required artworkId
                        required round

                        width: sectionShelf.cardWidth
                        hasMenu: false
                        onClicked: App.catalogArtist.openSectionCard(section.key, sectionCard.index)
                    }
                }

                Item { width: 1; height: 32 }
            }
        }

        Shelf {
            id: ownAlbums

            width: parent.width
            visible: !page.catalogue && page.model.albums.count > 0
            title: qsTr("Albums")
            model: page.catalogue ? null : page.model.albums

            delegate: CollectionCard {
                required property int index

                width: ownAlbums.cardWidth
                onClicked: page.model.openAlbum(index)
            }
        }

    }

    // Builds the sections' cards one section per turn, in page order.
    StagedBuild {
        id: stage
    }

    TrackMenus {
        id: menus
    }
}
