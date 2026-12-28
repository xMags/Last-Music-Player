pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Every mood, genre, decade or podcast topic, of which another page shows the first few.
Column {
    id: page

    required property string title
    required property CollectionCardModel categories
    // The categories are being asked for.
    property bool pending: App.home.worldLoading

    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane
    readonly property real inner: width - leftPadding - rightPadding

    signal opened(int index)

    leftPadding: Direction.mirrored ? rightGutter : Theme.contentGutter
    rightPadding: Direction.mirrored ? Theme.contentGutter : rightGutter
    bottomPadding: 40

    WorldPageHeader {
        width: page.inner
        title: page.title
    }

    CompactEmptyState {
        width: page.inner
        visible: page.categories.count === 0 && !page.pending
        compact: false
        text: qsTr("This list is not available right now.")
    }

    TileSkeletons {
        width: page.inner
        visible: page.categories.count === 0 && page.pending
        columns: grid.columns
        rowCount: 4
    }

    TileGrid {
        id: grid

        width: page.inner
        model: page.categories

        delegate: CategoryTile {
            id: category

            required property int index

            width: grid.tileWidth
            onClicked: page.opened(category.index)
        }
    }
}
