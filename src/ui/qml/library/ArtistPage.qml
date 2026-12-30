pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// An artist page with two sources: the local library (App.localArtist) and
// the catalogue (App.catalogArtist). The artist's picture and name with one row
// of buttons; the latest release beside the top songs (six, then all with "Show
// all"); then the library's album shelf, or the catalogue's sections (albums,
// singles and EPs, similar artists) with "See all".
// It scrolls in the content panel like any other page.
Item {
    id: page

    // App.localArtist or App.catalogArtist; their properties are named alike.
    property var model: App.localArtist
    readonly property bool catalogue: page.model === App.catalogArtist
    // The page is on its way, and placeholders stand for its parts.
    readonly property bool pending: page.catalogue && page.model.loading
    readonly property bool hasTopSongs: page.pending || page.model.topSongs.count > 0
    readonly property real gutter: Theme.contentGutter
    // The right side also keeps the scrollbar lane (scrollbar-gutter: stable).
    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane

    implicitHeight: content.implicitHeight

    InViewWatch {
        id: scroller

        target: page
    }

    // Stays where it is while the page scrolls over it.
    PictureGround {
        id: picture

        y: scrolled
        width: page.width
        height: viewHeight
        viewHeight: scroller.viewport?.height ?? 0
        scrolled: Math.max(0, scroller.viewport?.contentY ?? 0)
        person: true
        artworkUrl: page.model.artworkUrl
        artworkId: page.model.artworkId
        pending: page.catalogue && page.model.photoPending
    }

    Column {
        id: content

        x: Direction.place(page.gutter, width, page.width)
        width: page.width - (page.gutter + page.rightGutter)
        bottomPadding: 40
        spacing: 0

        PictureHeader {
            width: parent.width
            ground: picture
            kind: page.model.info === "" ? qsTr("Artist") : ""
            title: page.model.name
            byline: page.catalogue ? page.model.subtitle : ""
            info: page.model.info
            description: page.catalogue ? page.model.description : ""
            articleUrl: page.catalogue ? page.model.articleUrl : ""
            photoCredit: page.catalogue ? page.model.photoCredit : ""
            pending: page.pending
            textPending: page.catalogue && page.model.textPending
            canPlay: page.model.topSongs.count > 0
            showFollow: page.model.canFollow
            followed: page.model.followed
            followBusy: page.model.followBusy
            showShare: page.catalogue && App.share.available && page.model.canShare
            onBackClicked: App.navigator.back()
            onPlayClicked: page.model.play()
            onShuffleClicked: page.model.shuffle()
            onFollowClicked: page.model.toggleFollow()
            onShareClicked: page.model.share()
        }

        Item { width: 1; height: 30 }

        ErrorState {
            width: parent.width
            visible: page.catalogue && page.model.error !== ""
            title: page.catalogue ? page.model.error : ""
            onActionClicked: page.model.retry()
        }

        // The latest release beside the top songs, or over them where there is little room.
        Item {
            id: lead

            readonly property bool stacked: page.width <= 1000
            readonly property int gap: stacked ? 30 : 36
            readonly property bool hasRelease: page.catalogue && releases.count > 0
            // A third of the width for the release.
            readonly property real releaseWidth: stacked ? width : Math.max(320, (width - gap) / 3)
            readonly property real songsStart: hasRelease && !stacked ? releaseWidth + gap : 0

            width: parent.width
            height: Math.max(newest.visible ? newest.height : 0, topSongs.visible ? topSongs.y + topSongs.height : 0)
            visible: hasRelease || page.hasTopSongs

            Column {
                id: newest

                x: Direction.place(0, width, lead.width)
                width: page.hasTopSongs ? lead.releaseWidth : Math.min(lead.width, 420)
                visible: lead.hasRelease
                spacing: 16

                SectionHeader {
                    width: parent.width
                    title: qsTr("Latest release")
                }

                Repeater {
                    id: releases

                    model: page.catalogue ? App.catalogArtist.sectionCards("latest-release") : null

                    LatestRelease {
                        required property int index

                        width: newest.width
                        // The service names one; more would be older.
                        visible: index === 0
                        look: picture.look
                        onClicked: App.catalogArtist.openSectionCard("latest-release", index)
                        onMenuRequested: (at, fromKeyboard) =>
                            menus.openCard(releases.model, index, this, at, fromKeyboard)
                    }
                }
            }

            TopSongs {
                id: topSongs

                x: Direction.place(lead.songsStart, width, lead.width)
                y: lead.hasRelease && lead.stacked ? newest.height + lead.gap : 0
                width: lead.width - lead.songsStart
                visible: page.hasTopSongs
                artist: page.model
                look: picture.look
                pending: page.pending
                pill: page.catalogue ? qsTr("Trending") : ""
                onMenuRequested: (row, at, fromKeyboard) => menus.open(row, at.x, at.y, fromKeyboard)
            }
        }

        Item {
            width: 1
            height: 36
            visible: lead.visible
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
                // The latest release has its place beside the top songs.
                visible: section.key !== "latest-release"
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
                        onClicked: App.catalogArtist.openSectionCard(section.key, sectionCard.index)
                        onMenuRequested: (at, fromKeyboard) =>
                            menus.openCard(sectionShelf.model, sectionCard.index, sectionCard, at, fromKeyboard)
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
                id: ownAlbum

                required property int index

                width: ownAlbums.cardWidth
                onClicked: page.model.openAlbum(index)
                onMenuRequested: (at, fromKeyboard) =>
                    libraryMenu.openFor(ownAlbum, at, fromKeyboard, ownAlbum.kind, ownAlbum.key, ownAlbum.title)
            }
        }
    }

    // Builds the sections' cards one section per turn, in page order.
    StagedBuild {
        id: stage
    }

    CardMenus {
        id: menus
    }

    LibraryCardMenu {
        id: libraryMenu

        parent: page
    }
}
