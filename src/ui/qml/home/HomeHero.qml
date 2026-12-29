pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Home's hero (home.ts homeHeroMarkup; styles.css 2342-2600): the "Jump back
// in" card for the last song played, tinted by its cover, with the field
// lines, the 184px cover, the eyebrow, title (two lines), artist, Play and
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

        // A different hero: the backdrop, cover and words fade in, 450 ms.
        readonly property string heroKey: App.home.heroTitle + "\n" + App.home.heroArtworkUrl
        // The scrolling view the card sits in (the page's), found once.
        property Flickable viewport: null
        // Some of the card is on screen; the field rests while it is not
        // (the reference pauses it out of view too).
        readonly property bool inView: {
            if (card.viewport === null)
                return true
            // Read again as the page scrolls or its layout changes.
            const scrolled = card.viewport.contentY + card.viewport.height + card.viewport.contentHeight
            const top = card.mapToItem(card.viewport.contentItem, 0, 0).y
            return scrolled >= 0 && top + card.height > card.viewport.contentY
                && top < card.viewport.contentY + card.viewport.height
        }

        Component.onCompleted: {
            for (let up = card.parent; up; up = up.parent) {
                if (up instanceof Flickable) {
                    card.viewport = up as Flickable
                    return
                }
            }
        }
        property string shownKey: ""

        onHeroKeyChanged: {
            const first = card.shownKey === ""
            card.shownKey = card.heroKey
            if (!first && !Motion.reduced && card.visible)
                swap.restart()
        }

        ParallelAnimation {
            id: swap

            NumberAnimation { target: heroBackdrop; property: "opacity"; from: 0; to: 0.55; duration: 450; easing: Motion.ease }
            NumberAnimation { target: content; property: "opacity"; from: 0; to: 1; duration: 450; easing: Motion.ease }
        }

        // The backdrop and the field lines, cut to the card's rounded corners
        // inside its 1px border.
        RoundedClip {
            anchors.fill: parent
            anchors.margins: 1
            radius: 16 - 1

            // The cover's colour wash (16 x 16, softened and saturated),
            // stretched, quiet under the field lines.
            Item {
                id: heroBackdrop

                anchors.fill: parent
                opacity: 0.55

                CoverWash {
                    anchors.fill: parent
                    source: App.home.heroArtworkUrl
                }

                ArtTile {
                    anchors.fill: parent
                    visible: App.home.heroArtworkUrl.toString() === ""
                    radius: 0
                    artworkId: App.home.heroArtworkId
                    bare: true
                }
            }

            HeroField {
                anchors.fill: parent
                running: card.visible && card.inView
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: 16
            rotation: Direction.mirrored ? 180 : 0
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Qt.alpha(Theme.bg, 0.25) }
                GradientStop { position: 1; color: Qt.alpha(Theme.bg, 0.62) }
            }
            border.width: 1
            border.color: Theme.stroke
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
                    color: Theme.fgSecondary
                }

                AppText {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    text: App.home.heroTitle
                    font: Theme.heroTitle
                    lineHeight: Theme.lineHeightHeroTitle
                    lineHeightMode: Text.FixedHeight
                    color: Theme.fg
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }

                AppText {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    text: App.home.heroArtist
                    font: Theme.heroSub
                    color: Theme.fgSecondary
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

    AmbientPhase {
        id: silkClock

        running: shortcuts.visible && shortcutsInView.inView && !Motion.reduced && Motion.windowShown
        held: Motion.ambientHeld
        // The cloth never comes round to its start: it reads `elapsed` alone.
        period: 60000
        stepInterval: Motion.ambientSlowStep
        resume: true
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

                seconds: silkClock.elapsed / 1000
                width: (hero.width - 2 * 12) / 3
                onClicked: App.home.playQuickTile(tile.index)
                onMenuRequested: at => hero.tileMenuRequested(tile.index, tile, at)
            }
        }
    }
}
