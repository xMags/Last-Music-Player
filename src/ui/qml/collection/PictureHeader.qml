pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The top of an artist's, a playlist's, an album's or a podcast's page, over its PictureGround: the name
// and what is known about it at the start, clear of the picture, and one row of buttons:
// Shuffle, Play and saving or following at the start, the rest at the far end. An album and
// a podcast have their cover before the words.
Item {
    id: header

    required property PictureGround ground

    // "ALBUM", "PLAYLIST"...: said before `info`.
    property string kind: ""
    property string title: ""
    property string byline: ""
    property string info: ""
    property string description: ""
    property string articleUrl: ""
    property string photoCredit: ""
    // The page is on its way, or only its words are: placeholders stand for what is not known.
    property bool pending: false
    property bool textPending: pending

    // How much of the picture's height the words and the buttons go down to.
    property real pictureShare: 0.92
    // Without the row of buttons, for a page that has no songs.
    property bool bare: false
    property bool canPlay: true
    // For Play, as PagePlay takes them.
    property bool playing: false
    property bool started: false
    property bool showSave: false
    property bool saved: false
    property bool saveBusy: false
    property bool showFollow: false
    property bool followed: false
    property bool followBusy: false
    property string followLabel: followed ? qsTr("Remove from favourites") : qsTr("Add to favourites")
    property bool showFind: false
    property string findText: ""
    property string findPlaceholder: ""
    // The songs the download button is for; none, no button.
    property TrackListModel downloads: null
    property bool showShare: false
    property bool showMenu: false

    property bool finding: findText !== ""

    readonly property pageLook look: ground.look
    readonly property bool album: ground.album
    readonly property int coverSide: album ? Math.round(Math.min(236, width * 0.3)) : 0
    readonly property int wordsStart: album ? coverSide + 36 : 0
    // The buttons go below a cover that leaves them too little room beside it.
    readonly property bool buttonsBelow: album && width - wordsStart < 520
    readonly property int roomAbove: album ? 84 : 70
    readonly property int buttonsGap: bare ? 0 : 22
    readonly property string facts: {
        const first = kind.length > 2 ? kind.charAt(0) + kind.slice(1).toLowerCase() : kind
        return [first, info].filter(part => part !== "").join(" · ")
    }

    signal backClicked()
    signal playClicked()
    signal shuffleClicked()
    signal saveClicked(Item button)
    signal followClicked()
    signal shareClicked()
    signal downloadClicked()
    signal findCommitted(string text)
    signal menuClicked(Item button)

    function toggleFinding() {
        header.finding = !header.finding
        if (header.finding)
            field.forceActiveFocus(Qt.OtherFocusReason)
        else
            header.findCommitted("")
    }

    // Another playlist or album starts without a search.
    onTitleChanged: header.finding = header.findText !== ""

    implicitHeight: {
        const wordsHeight = words.implicitHeight + buttonsGap + buttons.height
        if (!album)
            return Math.max(ground.pictureSide * pictureShare, roomAbove + wordsHeight)
        if (buttonsBelow)
            return roomAbove + Math.max(coverSide, words.implicitHeight) + buttonsGap + buttons.height
        return roomAbove + Math.max(coverSide, wordsHeight)
    }

    Loader {
        x: Direction.place(0, width, header.width)
        y: header.roomAbove
        width: header.coverSide
        height: header.coverSide
        active: header.album
        sourceComponent: albumCover
    }

    Component {
        id: albumCover

        Item {
            id: cover

            readonly property bool awaitsFlight: App.coverFlight.landing === picture

            BoxShadow {
                anchors.fill: parent
                layers: Theme.shadowArt
                radius: picture.radius
                opacity: cover.awaitsFlight ? 0 : 1
            }

            CollectionCover {
                id: picture

                anchors.fill: parent
                radius: 10
                // Hidden while a card's cover flies into its place.
                opacity: cover.awaitsFlight ? 0 : 1
                Component.onCompleted: App.coverFlight.headerShown(picture)
                coverStyle: header.ground.coverStyle
                source: header.ground.artworkUrl
                silk: header.ground.silk
                artworkId: header.ground.artworkId
                collage: header.ground.collage
                pending: header.ground.pending
            }
        }
    }

    Column {
        id: words

        x: Direction.place(header.wordsStart, width, header.width)
        width: header.album ? header.width - header.wordsStart : Math.min(620, header.ground.width * 0.56)
        anchors.bottom: buttons.top
        anchors.bottomMargin: header.buttonsBelow
            ? header.buttonsGap + Math.max(0, header.coverSide - implicitHeight) : header.buttonsGap
        spacing: 6

        SkeletonLine {
            width: parent.width
            visible: header.pending && header.title === ""
            font: name.font
            barWidth: 320
            strong: true
        }

        AppText {
            id: name

            readonly property int size: header.ground.width <= 1000 ? 36 : 44

            width: parent.width
            visible: header.title !== ""
            text: header.title
            font.family: Theme.collectionTitle.family
            font.weight: Font.Bold
            font.pixelSize: size
            font.letterSpacing: -0.01 * size
            lineHeight: 1.12 * size
            lineHeightMode: Text.FixedHeight
            color: header.look.text
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            Accessible.role: Accessible.Heading
        }

        AppText {
            width: parent.width
            visible: header.byline !== ""
            text: header.byline
            font: Theme.stateTitle
            color: header.look.text
            elide: Text.ElideRight
        }

        SkeletonLine {
            width: parent.width
            visible: header.textPending && header.info === ""
            font: Theme.body
            barWidth: 180
        }

        AppText {
            width: parent.width
            visible: header.facts !== "" && !(header.textPending && header.info === "")
            text: Direction.parts(header.facts)
            font: Theme.body
            color: header.look.quiet
            elide: Text.ElideRight
        }

        PageNotes {
            width: parent.width
            topPadding: 8
            look: header.look
            text: header.description
            pending: header.textPending && header.byline === "" && header.ground.person
            articleUrl: header.articleUrl
            photoCredit: header.photoCredit
        }
    }

    RowLayout {
        id: buttons

        x: Direction.place(header.buttonsBelow ? 0 : header.wordsStart, width, header.width)
        width: header.width - (header.buttonsBelow ? 0 : header.wordsStart)
        height: header.bare ? 0 : 44
        visible: !header.bare
        anchors.bottom: parent.bottom
        spacing: 14
        // Gone before the bar with its own Play has come.
        opacity: Math.max(0, 1 - 2 * heading.arrival)

        // Shuffle, Play and saving, once there are songs.
        Repeater {
            model: header.pending && !header.canPlay ? [44, 160, 44] : []

            Skeleton {
                required property int modelData

                implicitWidth: modelData
                implicitHeight: 44
                radius: 22
                sweep: true
            }
        }

        PageAction {
            visible: header.canPlay
            look: header.look
            iconName: "player-shuffle"
            label: qsTr("Shuffle")
            onClicked: header.shuffleClicked()
        }

        PagePlay {
            visible: header.canPlay
            look: header.look
            playing: header.playing
            started: header.started
            onClicked: header.playClicked()
        }

        PageAction {
            id: saveButton

            visible: header.showSave
            enabled: !header.saveBusy
            look: header.look
            iconName: header.saved ? "check" : "plus"
            label: header.saved ? qsTr("Saved to your library") : qsTr("Save to your library")
            Accessible.checked: header.saved
            onClicked: header.saveClicked(saveButton)
        }

        PageAction {
            visible: header.showFollow
            enabled: !header.followBusy
            look: header.look
            iconName: header.followed ? "star-fill" : "star"
            label: header.followLabel
            Accessible.checked: header.followed
            onClicked: header.followClicked()
        }

        Item { Layout.fillWidth: true }

        FindField {
            id: field

            Layout.preferredWidth: 220
            Layout.minimumWidth: 110
            Layout.fillWidth: true
            Layout.maximumWidth: 220
            visible: header.showFind && header.finding
            ground: header.look.farButton
            query: header.findText
            placeholderText: header.findPlaceholder
            onQueryCommitted: text => header.findCommitted(text)
            onClosed: {
                header.finding = false
                findButton.forceActiveFocus(Qt.OtherFocusReason)
            }
        }

        PageAction {
            id: findButton

            visible: header.showFind
            look: header.look
            restColor: header.look.farButton
            iconName: "browse"
            label: qsTr("Find")
            onClicked: header.toggleFinding()
        }

        // A narrow page gives the find field their room.
        Loader {
            readonly property bool wanted: header.downloads !== null
                && (!header.finding || buttons.width >= 760)

            active: wanted
            visible: wanted && ((item as PageDownload)?.step ?? "") !== ""
            sourceComponent: download
        }

        PageAction {
            visible: header.showShare && (!header.finding || buttons.width >= 760)
            look: header.look
            restColor: header.look.farButton
            iconName: "share"
            label: qsTr("Share")
            onClicked: header.shareClicked()
        }

        PageAction {
            id: menuButton

            visible: header.showMenu
            look: header.look
            restColor: header.look.farButton
            iconName: "more"
            label: qsTr("More options")
            onClicked: header.menuClicked(menuButton)
        }
    }

    Component {
        id: download

        PageDownload {
            look: header.look
            restColor: header.look.farButton
            songs: header.downloads
            onDownloadRequested: header.downloadClicked()
        }
    }

    PageHeading {
        id: heading

        anchors.top: parent.bottom
        title: header.title
        info: header.info
        canPlay: header.canPlay
        playing: header.playing
        started: header.started
        onBackClicked: header.backClicked()
        onPlayClicked: header.playClicked()
    }

    // Arrives in the page cascade when the page has just opened.
    CascadeIn {
        target: words
    }
}
