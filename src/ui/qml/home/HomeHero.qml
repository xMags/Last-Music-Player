pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Home's hero (home.ts homeHeroMarkup; styles.css 2342-2600): the "Jump back
// in" card for the last song played, on silk in its cover's colours, with
// the 184px cover, the eyebrow, title (two lines), artist, Play and
// the menu; then the shortcuts to the user's own collections, three across.
Column {
    id: hero

    // Where a song's or a tile's menu opens (the page's coordinates).
    signal menuRequested(Item item, point at)
    signal tileMenuRequested(int row, Item item, point at)

    spacing: 12

    Item {
        id: card

        width: parent.width
        height: Math.max(232, content.implicitHeight + 2 * 24)
        visible: App.home.hasHero

        // A different hero: the cover and words fade in as the silk takes on its colours, 450 ms.
        readonly property string heroKey: App.home.heroTitle + "\n" + App.home.heroArtworkUrl
        property string shownKey: ""

        onHeroKeyChanged: {
            const first = card.shownKey === ""
            card.shownKey = card.heroKey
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
            id: heroCover

            source: App.home.heroArtworkUrl
            standIn: Theme.placeholderArt(App.home.heroArtworkId, false)
        }

        InViewWatch {
            id: cardInView

            target: card
        }

        SilkPicture {
            anchors.fill: parent
            look: heroCover.silk
            moving: cardInView.inView
            radius: 16
            foot: 0
            // The card is much wider than it is high.
            folds: 2
        }

        RowLayout {
            id: content

            x: 24
            width: parent.width - 48
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 24
            spacing: 24

            Item {
                Layout.preferredWidth: 184
                Layout.preferredHeight: 184
                Layout.alignment: Qt.AlignBottom

                ArtTile {
                    anchors.fill: parent
                    radius: 10
                    shadow: true
                    shadowLayers: Theme.shadowHeroArt
                    source: App.home.heroArtworkUrl
                    artworkId: App.home.heroArtworkId
                    successive: true
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 4
                spacing: 0

                AppText {
                    text: qsTr("JUMP BACK IN")
                    font: Theme.collectionEyebrow
                    color: Theme.fullscreenSecondaryText
                }

                AppText {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    text: App.home.heroTitle
                    font: Theme.heroTitle
                    lineHeight: Theme.lineHeightHeroTitle
                    lineHeightMode: Text.FixedHeight
                    color: Theme.fullscreenText
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }

                AppText {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    text: App.home.heroArtist
                    font: Theme.heroSub
                    color: Theme.fullscreenSecondaryText
                    elide: Text.ElideRight
                }

                Row {
                    Layout.topMargin: 20
                    spacing: 10

                    HeroButton {
                        kind: HeroButton.Play
                        iconName: "play"
                        text: qsTr("Play")
                        Accessible.name: qsTr("Play %1 by %2").arg(App.home.heroTitle).arg(App.home.heroArtist)
                        onClicked: App.home.playHero()
                    }

                    HeroButton {
                        visible: App.home.heroHasRadio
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
                            hero.menuRequested(more, Qt.point(Direction.place(0, 0, more.width), more.height + 4))
                        }
                    }
                }
            }
        }
    }

    InViewWatch {
        id: shortcutsInView

        target: shortcuts
    }

    // The shortcuts: 64px rows, three across, 12px apart.
    Grid {
        id: shortcuts

        width: parent.width
        visible: App.home.quickTiles.count > 0
        columns: 3
        spacing: 12

        Repeater {
            model: App.home.quickTiles

            QuickTile {
                id: tile

                moving: shortcutsInView.inView
                width: (hero.width - 2 * 12) / 3
                onClicked: App.home.playQuickTile(tile.index)
                onMenuRequested: at => hero.tileMenuRequested(tile.index, tile, at)
            }
        }
    }
}
