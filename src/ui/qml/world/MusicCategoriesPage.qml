pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Every mood, genre or decade, of which Home shows the first few.
Column {
    id: page

    required property string title
    required property CollectionCardModel categories
    // The tile, when it is not a CategoryTile; it handles its own clicks.
    property alias delegate: grid.delegate

    readonly property alias tileWidth: grid.tileWidth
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
        visible: page.categories.count === 0 && !App.home.worldLoading
        compact: false
        text: qsTr("This list is not available right now.")
    }

    TileSkeletons {
        width: page.inner
        visible: page.categories.count === 0 && App.home.worldLoading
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
