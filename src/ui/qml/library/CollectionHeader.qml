pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LastMusicPlayer

// The header every collection page shares (collection-header.ts; views.css
// 361-571): the back link, then a 16px-rounded card tinted by the cover's
// own colours (the cover drawn tiny and stretched, at 0.55, under a wash of
// the page colour from 20% to 68% across), the cover (188 to 232px, 28% of
// the card), and the words: eyebrow, title, description, the info line with
// its bold byline, and the action row resting on the cover's bottom edge:
// Play, Shuffle and the menu, and the List / Grid switch at the end.
Column {
    id: header

    property string backLabel: ""
    property string eyebrow: ""
    property string title: ""
    property string description: ""
    property string byline: ""
    property string info: ""
    property bool canPlay: true
    // For Play, as PlayPill takes them.
    property bool playing: false
    property bool started: false
    property bool showShuffle: true
    property bool showMenu: true
    // The menu has something besides playing (Rename, Delete), so it shows
    // while the collection is empty too.
    property bool menuWithoutSongs: false
    property bool showViewSwitch: true
    // The cover, as CollectionCover takes it.
    property string coverStyle: "image"
    property url artworkUrl
    property silkLook silk
    property string artworkId: ""
    // The page is still loading: its picture, words and buttons are not all
    // known yet, and placeholders stand for those that are not.
    property bool pending: false
    property var collage: []
    property bool roundCover: false
    // A Follow button (artist pages), its state, and whether a change is on its way.
    // The round Share button, after Shuffle; Download after it.
    property bool showShare: false
    // A catalogue album or playlist's Save (collection-header.ts saveButton):
    // a round bookmark after Shuffle, accent once saved, waiting while busy.
    property bool showSave: false
    property bool saved: false
    property bool saveBusy: false
    property bool showDownload: false
    property bool showFollow: false
    // A podcast's Follow, right after Play.
    property bool showPodcastFollow: false
    property bool followed: false
    property bool followBusy: false

    signal backClicked()
    signal playClicked()
    signal shuffleClicked()
    signal followClicked()
    signal shareClicked()
    signal saveClicked(Item button)
    signal downloadClicked()
    // `at` is in the header's coordinates.
    signal menuClicked(point at)

    spacing: 0

    // .collection-back: 16px above, 14px below, accent, a turned chevron.
    Item { width: 1; height: 16 }

    // 16px tall, as the reference lays the 12.5px line out.
    Item {
        id: back

        anchors.left: parent.left
        implicitWidth: backRow.implicitWidth
        implicitHeight: 16

        Row {
            id: backRow

            anchors.verticalCenter: parent.verticalCenter
            spacing: 6

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: "chevron"
                size: 14
                rotation: 180
                color: Theme.accentColor
            }

            AppText {
                text: header.backLabel
                font: Theme.collectionBack
                color: Theme.accentColor
            }
        }

        HoverHandler { cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: header.backClicked() }
        Accessible.role: Accessible.Link
        Accessible.name: header.backLabel
    }

    Item { width: 1; height: 14 }

    Item {
        id: card

        readonly property real artSize: Math.max(188, Math.min(232, width * 0.28))
        readonly property real gap: Math.max(20, Math.min(32, width * 0.034))

        width: parent.width
        // border-box: 24px padding inside a 1px border on each side.
        readonly property real inset: 24 + 1

        height: Math.max(artSize, copy.implicitHeight) + 2 * inset

        // The tint: the cover's colours only, stretched over the card. It
        // fades in when it appears or changes (wash-in, views.css 402-403).
        // Cut to the card's corners inside its 1px border.
        RoundedClip {
            id: tint

            anchors.fill: parent
            anchors.margins: 1
            radius: 16 - 1
            opacity: 0.55

            function washIn() {
                if (!Motion.reduced)
                    washAnimation.restart()
            }

            Component.onCompleted: washIn()

            NumberAnimation {
                id: washAnimation

                target: tint
                property: "opacity"
                from: 0
                to: 0.55
                duration: 400
                easing: Motion.ease
            }

            Connections {
                target: header

                function onArtworkUrlChanged() {
                    tint.washIn()
                }
            }

            Image {
                anchors.fill: parent
                source: header.coverStyle === "collage" && header.collage.length > 0 ? header.collage[0]
                    : header.artworkUrl
                sourceSize.width: 16
                sourceSize.height: 16
                fillMode: Image.Stretch
                smooth: true
                asynchronous: true
            }

            CollectionCover {
                anchors.fill: parent
                visible: header.coverStyle === "silk"
                    || (header.coverStyle === "image" && header.artworkUrl.toString() === "" && !header.pending)
                coverStyle: header.coverStyle === "silk" ? "silk" : "image"
                silk: header.silk
                artworkId: header.artworkId
                radius: 0
                plain: true
            }
        }

        // The page colour over the tint, lighter on the cover's side.
        Rectangle {
            anchors.fill: parent
            radius: 16
            rotation: Direction.mirrored ? 180 : 0
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Qt.alpha(Theme.bg, 0.20) }
                GradientStop { position: 1; color: Qt.alpha(Theme.bg, 0.68) }
            }
            border.width: 1
            border.color: Theme.stroke
        }

        Item {
            id: art

            x: Direction.place(card.inset, width, card.width)
            y: card.inset
            width: card.artSize
            height: card.artSize

            BoxShadow {
                anchors.fill: parent
                layers: Theme.shadowArt
                radius: header.roundCover ? width / 2 : 12
                opacity: App.coverFlight.landing === headerCover ? 0 : 1
            }

            CollectionCover {
                id: headerCover

                anchors.fill: parent
                // Hidden while a card's cover flies into its place.
                opacity: App.coverFlight.landing === headerCover ? 0 : 1
                Component.onCompleted: App.coverFlight.headerShown(headerCover)
                coverStyle: header.coverStyle
                source: header.artworkUrl
                silk: header.silk
                pending: header.pending
                artworkId: header.artworkId
                collage: header.collage
                radius: header.roundCover ? width / 2 : 12
            }
        }

        ColumnLayout {
            id: copy

            readonly property real startX: card.inset + card.artSize + card.gap

            x: Direction.place(startX, width, card.width)
            y: card.inset
            width: card.width - startX - card.inset
            height: card.artSize
            spacing: 6

            SkeletonLine {
                Layout.fillWidth: true
                visible: header.pending && header.eyebrow === ""
                font: Theme.collectionEyebrow
                barWidth: 64
            }

            AppText {
                Layout.fillWidth: true
                visible: header.eyebrow !== "" || !header.pending
                text: header.eyebrow
                font: Theme.collectionEyebrow
                color: Theme.fgSecondary
            }

            SkeletonLine {
                Layout.fillWidth: true
                visible: header.pending && header.title === ""
                font: titleText.font
                barWidth: 320
                strong: true
            }

            AppText {
                id: titleText

                Layout.fillWidth: true
                visible: header.title !== "" || !header.pending
                text: header.title
                // clamp(26px, 5.4cqi, 44px) of the card.
                font.family: Theme.collectionTitle.family
                font.weight: Theme.collectionTitle.weight
                font.letterSpacing: Theme.collectionTitle.letterSpacing
                font.pixelSize: Math.max(26, Math.min(44, card.width * 0.054))
                color: Theme.fg
                elide: Text.ElideRight
                maximumLineCount: 1
            }

            // mountCollectionNotes: two lines; only when that hides text do
            // they take a click ("Read more"), opening the full notes in
            // place and closing them again ("Show less"). The text colour
            // on hover then.
            AppText {
                id: notes

                property bool expanded: false
                readonly property bool hasMore: expanded || truncated

                Layout.fillWidth: true
                Layout.maximumWidth: 680
                visible: header.description !== ""
                text: header.description
                font: Theme.collectionDescription
                lineHeight: Theme.lineHeightCollectionDescription
                lineHeightMode: Text.FixedHeight
                color: notes.hasMore && notesHover.hovered ? Theme.fg : Theme.fgSecondary
                wrapMode: Text.Wrap
                maximumLineCount: expanded ? 10000 : 2
                elide: Text.ElideRight
                Accessible.role: notes.hasMore ? Accessible.Button : Accessible.StaticText
                Accessible.name: text

                ToolTip.visible: notesHover.hovered && notes.hasMore
                ToolTip.text: notes.expanded ? qsTr("Show less") : qsTr("Read more")
                ToolTip.delay: 500

                HoverHandler {
                    id: notesHover

                    cursorShape: notes.hasMore ? Qt.PointingHandCursor : Qt.ArrowCursor
                }

                TapHandler {
                    enabled: notes.hasMore
                    onTapped: notes.expanded = !notes.expanded
                }

                Connections {
                    target: header

                    // Another collection's notes start closed.
                    function onDescriptionChanged() {
                        notes.expanded = false
                    }
                }
            }

            SkeletonLine {
                Layout.fillWidth: true
                visible: header.pending && header.info === "" && header.byline === ""
                font: Theme.collectionInfo
                barWidth: 220
            }

            Row {
                Layout.fillWidth: true
                spacing: 0
                clip: true
                visible: header.info !== "" || header.byline !== ""

                AppText {
                    visible: header.byline !== ""
                    text: header.byline
                    font: Theme.collectionInfoStrong
                    color: Theme.fg
                }

                AppText {
                    text: Direction.parts((header.byline !== "" && header.info !== "" ? " · " : "") + header.info)
                    font: Theme.collectionInfo
                    color: Theme.fgSecondary
                }
            }

            Item { Layout.fillHeight: true }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                // Play and the round buttons after it, once there are songs.
                Repeater {
                    model: header.pending && !header.canPlay ? [92, 40, 40] : []

                    Skeleton {
                        required property int modelData

                        implicitWidth: modelData
                        implicitHeight: 40
                        radius: 20
                        sweep: true
                    }
                }

                PlayPill {
                    visible: header.canPlay
                    playing: header.playing
                    started: header.started
                    onClicked: header.playClicked()
                }

                PodcastFollowButton {
                    visible: header.showPodcastFollow
                    followed: header.followed
                    onClicked: header.followClicked()
                }

                RoundAction {
                    visible: header.canPlay && header.showShuffle
                    iconName: "shuffle"
                    toolTip: qsTr("Shuffle")
                    Accessible.name: qsTr("Shuffle")
                    onClicked: header.shuffleClicked()
                }

                RoundAction {
                    id: saveButton

                    visible: header.showSave
                    enabled: !header.saveBusy
                    iconName: header.saved ? "bookmark-fill" : "bookmark"
                    accent: header.saved
                    toolTip: header.saved ? qsTr("Saved to your library") : qsTr("Save to your library")
                    Accessible.name: toolTip
                    Accessible.checked: header.saved
                    onClicked: header.saveClicked(saveButton)
                }

                RoundAction {
                    visible: header.showShare
                    iconName: "share"
                    toolTip: qsTr("Share")
                    Accessible.name: qsTr("Share")
                    onClicked: header.shareClicked()
                }

                RoundAction {
                    visible: header.showDownload
                    iconName: "download"
                    toolTip: qsTr("Download")
                    Accessible.name: qsTr("Download")
                    onClicked: header.downloadClicked()
                }

                RoundAction {
                    id: menuButton

                    visible: header.showMenu && (header.canPlay || header.menuWithoutSongs)
                    iconName: "more"
                    Accessible.name: qsTr("More options")
                    onClicked: header.menuClicked(menuButton.mapToItem(header, menuButton.width / 2, menuButton.height))
                }

                FollowButton {
                    visible: header.showFollow
                    followed: header.followed
                    busy: header.followBusy
                    onClicked: header.followClicked()
                }

                Item { Layout.fillWidth: true }

                ViewSwitch {
                    visible: header.showViewSwitch && (header.canPlay || header.pending)
                }
            }
        }
    }

    Item {
        width: 1
        height: 18

        PageHeading {
            backLink: back
            title: header.title
            info: header.info
            canPlay: header.canPlay
            playing: header.playing
            started: header.started
            hasCover: true
            roundCover: header.roundCover
            coverStyle: header.coverStyle
            artworkUrl: header.artworkUrl
            silk: header.silk
            artworkId: header.artworkId
            collage: header.collage
            onBackClicked: header.backClicked()
            onPlayClicked: header.playClicked()
        }
    }

    // Arrives in the page cascade when the page has just opened.
    CascadeIn {
        target: header
    }
}
