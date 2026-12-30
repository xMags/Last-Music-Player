pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The Songs page as a table from edge to edge. Its headings stay at the top; clicking one
// sorts by it, clicking it again turns the order round.
Item {
    id: table

    readonly property Flickable view: list

    // As on the page around it (LibraryPart).
    property int topInset: 0
    property int marginUnderBar: 0

    SongColumns {
        id: sizes

        tableWidth: table.width
        lastNumber: App.library.songs.totalCount
    }

    signal activated(int row)
    signal likeRequested(int row)
    signal menuRequested(int row, point at, bool fromKeyboard)

    component HeadCell: T.AbstractButton {
        id: head

        required property string sort
        property string iconName: ""
        property bool numeric: false
        // The heart and the plays start with the most.
        property bool startsDescending: false
        readonly property bool chosen: App.library.songsSort === sort
        readonly property bool descending: startsDescending !== App.library.songsReversed

        height: 41
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.name: qsTr("Sort by %1").arg(text)
        onClicked: App.library.sortBy(head.sort)

        HoverHandler { cursorShape: Qt.PointingHandCursor }

        contentItem: Item {
            Row {
                readonly property real space: head.width
                readonly property real start: head.numeric ? space - width - sizes.cellPadding
                    : head.iconName !== "" ? (space - width) / 2 : sizes.cellPadding

                x: Direction.place(start, width, space)
                anchors.verticalCenter: parent.verticalCenter
                spacing: 6

                Icon {
                    visible: head.iconName !== ""
                    name: head.iconName
                    size: 14
                    color: head.chosen ? Theme.fg : Theme.fgSecondary
                }

                AppText {
                    visible: head.iconName === ""
                    text: head.text
                    font: head.chosen ? Theme.collectionInfoStrong : Theme.collectionInfo
                    color: head.chosen || head.hovered ? Theme.fg : Theme.fgSecondary
                }

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: head.chosen
                    name: "chevron"
                    size: 11
                    rotation: head.descending ? 90 : -90
                    color: Theme.fg
                }
            }
        }

        FocusRing {
            shown: head.visualFocus
            controlRadius: Theme.radiusSm
            offset: -2
        }
    }

    ListView {
        id: list

        anchors.fill: parent
        displayMarginBeginning: table.marginUnderBar
        preferredHighlightBegin: table.topInset + headings.height
        preferredHighlightEnd: height
        highlightRangeMode: ListView.ApplyRange
        boundsBehavior: Flickable.StopAtBounds
        reuseItems: true
        keyNavigationEnabled: true
        currentIndex: -1
        bottomMargin: 32
        model: App.library.songs

        header: Item {
            width: list.width
            height: table.topInset + headings.height
        }

        delegate: LibrarySongRow {
            id: row

            width: list.width
            columns: sizes
            onClicked: table.activated(row.index)
            onLikeRequested: table.likeRequested(row.index)
            onMenuRequested: (at, fromKeyboard) => table.menuRequested(row.index, row.mapToItem(table, at), fromKeyboard)
        }

        AppScrollBar.vertical: AppScrollBar {
            laneTopMargin: table.topInset + headings.height
        }

        WheelScroll { flickable: list }
    }

    // Over the list and not its header, so that the rows blur behind it as behind the bar.
    Item {
        id: headings

        y: table.topInset
        width: table.width
        height: 42

        BarGlass {
            backdrop: list
        }

        // The headings take the presses, not the rows behind them.
        MouseArea { anchors.fill: parent }

        Row {
            // As wide as a song's row, so that a mirrored one starts at the same edge.
            width: parent.width
            leftPadding: Direction.mirrored ? 0 : sizes.edgePadding + sizes.number
            rightPadding: Direction.mirrored ? sizes.edgePadding + sizes.number : 0

            HeadCell {
                width: sizes.title
                sort: "Title"
                text: qsTr("Title")
            }

            HeadCell {
                width: sizes.time
                numeric: true
                sort: "Duration"
                text: qsTr("Time")
            }

            HeadCell {
                width: sizes.artist
                sort: "Artist"
                text: qsTr("Artist")
            }

            HeadCell {
                width: sizes.album
                sort: "Album"
                text: qsTr("Album")
            }

            HeadCell {
                visible: sizes.wide
                width: sizes.genre
                sort: "Genre"
                text: qsTr("Genre")
            }

            HeadCell {
                width: sizes.heart
                sort: "Liked"
                text: qsTr("Liked")
                iconName: "heart"
                startsDescending: true
            }

            HeadCell {
                visible: sizes.wide
                width: sizes.plays
                numeric: true
                sort: "MostPlayed"
                text: qsTr("Plays")
                startsDescending: true
            }
        }
    }
}
