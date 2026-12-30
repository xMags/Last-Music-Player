pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// A local collection's page (App.collection): its picture and its name, one row of buttons,
// then the songs in the saved List or Grid layout. In List, Ctrl and Shift clicks select songs
// and a bar at the bottom acts on them; a user playlist in its own order, unfiltered, can be
// put in a new order by dragging its rows. The page fills the panel and its list scrolls
// itself.
Item {
    id: page

    readonly property real gutter: Theme.contentGutter
    // The right side also keeps the scrollbar lane (scrollbar-gutter: stable).
    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane
    readonly property CollectionViewModel model: App.collection
    property Flickable currentView: songs.view

    ScrollMemory {
        target: page.currentView
    }

    PictureGround {
        id: picture

        anchors.fill: parent
        viewHeight: page.height
        scrolled: songs.view !== null ? songs.offsetOf(songs.view) : 0
        album: page.model.kind === "album" || page.model.kind === "album-collection"
        coverStyle: page.model.coverStyle
        artworkUrl: page.model.artworkUrl
        silk: page.model.silk
        artworkId: page.model.artworkId
        collage: page.model.collage
    }

    Component {
        id: top

        Column {
            width: parent ? parent.width : 0
            bottomPadding: 30
            spacing: 30

            PictureHeader {
                readonly property bool hasSongs: page.model.songCount > 0 || page.model.findText !== ""

                width: parent.width
                ground: picture
                kind: page.model.eyebrow
                title: page.model.title
                description: page.model.description
                byline: page.model.byline
                info: page.model.info
                canPlay: hasSongs
                showFind: hasSongs
                findText: page.model.findText
                findPlaceholder: page.model.findPlaceholder
                showShare: App.share.available && page.model.songCount > 0
                downloads: App.capabilities.downloadSongs ? page.model.tracks : null
                showMenu: hasSongs || songsMenu.extras.length > 0
                onBackClicked: App.navigator.back()
                onPlayClicked: page.model.play()
                onShuffleClicked: page.model.shuffle()
                onShareClicked: page.model.share()
                onDownloadClicked: page.model.download()
                onFindCommitted: text => page.model.findText = text
                onMenuClicked: button => songsMenu.openUnder(button)
            }

            AppText {
                width: parent.width
                visible: page.model.tracks.count === 0
                text: page.model.emptyText
                font: Theme.body
                color: picture.look.quiet
                wrapMode: Text.Wrap
            }
        }
    }

    Component {
        id: others

        OtherAlbums {
            width: parent ? parent.width : 0
            byArtist: page.model.moreByArtist
            alike: page.model.moreLikeThis
        }
    }

    TrackListView {
        id: songs

        anchors.fill: parent
        topInset: picture.barHeight
        ground: picture
        numbered: picture.album
        albumArtist: page.model.byline
        model: page.model.tracks
        grid: App.settings.trackView !== "list"
        sidePadding: page.gutter
        rightSidePadding: page.rightGutter
        bottomMargin: page.model.selectedCount > 0 ? 96 : 32
        header: top
        footer: picture.album ? others : null
        selectable: true
        compact: page.model.compact
        reorderable: page.model.canReorder
        onActivated: row => page.model.activate(row, false, false)
        onSelectRequested: (row, extend) => page.model.activate(row, !extend, extend)
        onLikeRequested: row => page.model.like(row)
        onDragStarted: page.model.loadAll()
        onMoveRequested: (from, to) => page.model.moveRow(from, to)
        onMenuRequested: (row, at, fromKeyboard) => {
            page.model.prepareMenu(row)
            menus.open(songs, at.x, at.y, fromKeyboard)
        }
    }

    // The selection bar: how many, then what can be done with them.
    Rectangle {
        id: selectionBar

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        visible: page.model.selectedCount > 0
        width: barRow.implicitWidth + 2 * 16
        height: 52
        radius: 26
        color: Theme.surfaceElev
        border.width: 1
        border.color: Theme.stroke

        BoxShadow {
            z: -1
            anchors.fill: parent
            layers: Theme.shadowFlyout
            radius: parent.radius
        }

        RowLayout {
            id: barRow

            anchors.centerIn: parent
            spacing: 8

            AppText {
                Layout.rightMargin: 6
                text: qsTr("%1 selected").arg(page.model.selectedCount)
                font: Theme.collectionInfoStrong
                color: Theme.fg
            }

            AppButton {
                text: qsTr("Add to queue")
                iconName: "queue"
                onClicked: page.model.queueSelection()
            }

            AppButton {
                id: moveButton

                visible: page.model.userPlaylist
                enabled: page.model.moveTargets.length > 0
                text: qsTr("Move to playlist")
                iconName: "playlist-add"
                onClicked: {
                    moveItems.clear()
                    for (const target of page.model.moveTargets)
                        moveItems.addItem(target.id, target.label)
                    moveMenu.openAbove(moveButton)
                }
            }

            AppButton {
                visible: page.model.userPlaylist
                text: qsTr("Remove")
                iconName: "trash"
                variant: AppButton.Danger
                onClicked: page.model.removeSelection()
            }

            IconButton {
                iconName: "close"
                Accessible.name: qsTr("Clear selection")
                onClicked: page.model.clearSelection()
            }
        }
    }

    SongsMenu {
        id: songsMenu

        canPlay: page.model.songCount > 0
        sorts: page.model.sorts
        sort: page.model.sort
        extras: {
            if (page.model.userPlaylist) {
                return [
                    { id: "rename", label: qsTr("Rename playlist"), danger: false },
                    { id: "delete", label: qsTr("Delete playlist"), danger: true }
                ]
            }
            if (page.model.kind === "album-collection")
                return [{ id: "delete", label: qsTr("Delete album"), danger: true }]
            return []
        }
        onPlayNextRequested: page.model.playNextAll()
        onQueueRequested: page.model.addAllToQueue()
        onSortChosen: index => page.model.sort = index
        onExtraChosen: itemId => {
            if (itemId === "rename")
                App.collections.requestRename(page.model.key, page.model.title)
            else
                App.collections.requestDelete(page.model.kind, page.model.key, page.model.title)
        }
    }

    MenuItemListModel {
        id: moveItems
    }

    ActionMenu {
        id: moveMenu

        items: moveItems
        onTriggered: itemId => page.model.moveSelection(itemId)
    }

    Connections {
        target: page.model

        function onNotice(text) {
            App.toasts.show(text)
        }
    }

    TrackMenus {
        id: menus
    }
}
