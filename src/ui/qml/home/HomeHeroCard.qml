pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The "Jump back in" card for the last song played, on silk in its cover's colours: the
// cover, then the title, the artist, Play and the menu. It takes any size: the cover and
// the title shrink with it, and a narrow card leaves Radio to the menu.
Item {
    id: card

    property bool moving: true

    readonly property int inset: 24
    readonly property int gap: width >= wideWidth ? 24 : 18
    readonly property int wideWidth: 520
    readonly property int smallestCover: 96
    readonly property real innerWidth: width - 2 * inset
    readonly property real innerHeight: height - 2 * inset
    // The buttons always fit beside the cover.
    readonly property real coverSide: Math.max(smallestCover, Math.min(innerHeight, (innerWidth - gap) * 0.42,
                                                                       innerWidth - gap - buttons.implicitWidth))

    // The cover's shadow stays on the card.
    clip: true

    // Where the song's menu opens, in the coordinates of `item`.
    signal menuRequested(Item item, point at)

    // A different song: the cover and words fade in as the silk takes on its colours.
    readonly property string songKey: App.home.heroTitle + "\n" + App.home.heroArtworkUrl
    property string shownKey: ""

    onSongKeyChanged: {
        const first = card.shownKey === ""
        card.shownKey = card.songKey
        if (!first && !Motion.reduced && card.visible)
            swap.restart()
    }

    NumberAnimation {
        id: swap

        target: content
        property: "opacity"
        from: 0
        to: 1
        duration: 450
        easing: Motion.ease
    }

    CoverShades {
        id: cover

        source: App.home.heroArtworkUrl
        standIn: Theme.placeholderArt(App.home.heroArtworkId, false)
    }

    SilkPicture {
        anchors.fill: parent
        look: cover.silk
        moving: card.moving
        foot: 0
        folds: card.width > 2 * card.height ? 2 : 1
    }

    Item {
        id: content

        anchors.fill: parent
        anchors.margins: card.inset

        ArtTile {
            id: art

            x: Direction.place(0, width, parent.width)
            anchors.bottom: parent.bottom
            width: card.coverSide
            height: card.coverSide
            radius: 10
            shadow: true
            shadowLayers: Theme.shadowHeroArt
            source: App.home.heroArtworkUrl
            artworkId: App.home.heroArtworkId
            successive: true
        }

        ColumnLayout {
            id: words

            x: Direction.place(card.coverSide + card.gap, width, parent.width)
            width: card.innerWidth - card.coverSide - card.gap
            anchors.bottom: parent.bottom
            spacing: 0

            AppText {
                id: eyebrow

                Layout.fillWidth: true
                text: qsTr("Jump back in")
                font: Theme.heroEyebrow
                color: Theme.fullscreenSecondaryText
                elide: Text.ElideRight
            }

            // As large as the room allows: a long title gets smaller before it is cut.
            Item {
                id: titlePlace

                readonly property real room: card.innerHeight - eyebrow.implicitHeight - artist.implicitHeight
                    - (version.visible ? version.implicitHeight + version.Layout.topMargin : 0)
                    - buttons.implicitHeight - Layout.topMargin - artist.Layout.topMargin - buttons.Layout.topMargin

                Layout.fillWidth: true
                Layout.topMargin: 8
                implicitHeight: title.contentHeight

                AppText {
                    id: title

                    width: parent.width
                    height: Math.max(0, titlePlace.room)
                    text: App.home.heroName
                    font: Theme.heroTitle
                    fontSizeMode: Text.Fit
                    minimumPixelSize: 18
                    lineHeight: 1.05
                    color: Theme.fullscreenText
                    wrapMode: Text.WordWrap
                    maximumLineCount: card.width >= card.wideWidth ? 2 : 4
                    elide: Text.ElideRight
                    clip: contentWidth > width
                }
            }

            AppText {
                id: version

                Layout.fillWidth: true
                Layout.topMargin: 4
                visible: text !== ""
                text: App.home.heroVersion
                font: Theme.quickTitle
                color: Theme.fullscreenText
                elide: Text.ElideRight
            }

            AppText {
                id: artist

                Layout.fillWidth: true
                Layout.topMargin: 6
                text: App.home.heroArtist
                font: Theme.heroSub
                color: Theme.fullscreenSecondaryText
                elide: Text.ElideRight
            }

            Row {
                id: buttons

                Layout.topMargin: 18
                spacing: 10

                HeroButton {
                    kind: HeroButton.Play
                    iconName: "play"
                    text: qsTr("Play")
                    Accessible.name: qsTr("Play %1 by %2").arg(App.home.heroTitle).arg(App.home.heroArtist)
                    onClicked: App.home.playHero()
                }

                HeroButton {
                    visible: App.home.heroHasRadio && card.width >= card.wideWidth
                    kind: HeroButton.Radio
                    iconName: "radio"
                    text: qsTr("Radio")
                    toolTip: qsTr("Start a radio from this song")
                    Accessible.name: qsTr("Start a radio from %1").arg(App.home.heroTitle)
                    onClicked: App.home.startHeroRadio()
                }

                HeroButton {
                    id: more

                    kind: HeroButton.More
                    iconName: "more"
                    toolTip: qsTr("More")
                    Accessible.name: qsTr("More options for %1").arg(App.home.heroTitle)
                    onClicked: {
                        App.home.prepareHeroMenu()
                        card.menuRequested(more, Qt.point(Direction.place(0, 0, more.width), more.height + 4))
                    }
                }
            }
        }
    }
}
