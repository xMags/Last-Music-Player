pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Every mood, genre, decade or podcast topic, of which another page shows the first few.
Column {
    id: page

    required property string title
    required property CollectionCardModel categories
    // The categories are being asked for.
    property bool pending: App.home.worldLoading || App.home.catalogSkeleton
    // Said when they did not come.
    required property string notLoadedText
    property string kindIcon: "nav-grid"

    // The tiles, unless a page has cards of its own.
    property alias delegate: grid.delegate
    property int columns: inner < 660 ? 2 : 4
    property int spacingBetween: 12
    property real tileHeight: 104
    readonly property alias tileWidth: grid.tileWidth

    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane
    readonly property real inner: width - leftPadding - rightPadding

    signal opened(int index)
    signal retryRequested()

    leftPadding: Direction.mirrored ? rightGutter : Theme.contentGutter
    rightPadding: Direction.mirrored ? Theme.contentGutter : rightGutter
    bottomPadding: 40

    WorldPageHeader {
        width: page.inner
        title: page.title
    }

    ListNotLoaded {
        width: page.inner
        visible: page.categories.count === 0 && !page.pending
        iconName: page.kindIcon
        title: page.notLoadedText
        onActionClicked: page.retryRequested()
    }

    TileSkeletons {
        width: page.inner
        visible: page.categories.count === 0 && page.pending
        columns: page.columns
        spacing: page.spacingBetween
        tileHeight: page.tileHeight
        rowCount: 4
    }

    TileGrid {
        id: grid

        width: page.inner
        columns: page.columns
        spacing: page.spacingBetween
        model: page.categories

        delegate: CategoryTile {
            id: category

            required property int index

            width: grid.tileWidth
            onClicked: page.opened(category.index)
        }
    }
}
