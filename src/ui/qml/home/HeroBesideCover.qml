import QtQuick
import LastMusicPlayer

// "Jump back in" across the page: the cover, then the words over Play, Radio and the menu.
Item {
    id: content

    readonly property int gap: 24

    signal menuRequested(Item item, point at)

    HeroArt {
        id: art

        x: Direction.place(0, width, content.width)
        width: content.height
        height: content.height
    }

    Column {
        id: words

        x: Direction.place(art.width + content.gap, width, content.width)
        anchors.bottom: parent.bottom
        width: content.width - art.width - content.gap
        spacing: 6

        AppText {
            id: eyebrow

            width: parent.width
            text: qsTr("Jump back in")
            font: Theme.heroEyebrow
            color: Theme.fullscreenSecondaryText
            elide: Text.ElideRight
        }

        HeroTitle {
            width: parent.width
            room: content.height - eyebrow.implicitHeight - artist.implicitHeight - buttons.height - 3 * words.spacing
                - (version.visible ? version.implicitHeight + words.spacing : 0)
        }

        AppText {
            id: version

            width: parent.width
            visible: text !== ""
            text: App.home.heroVersion
            font: Theme.quickTitle
            color: Theme.fullscreenText
            elide: Text.ElideRight
        }

        AppText {
            id: artist

            width: parent.width
            text: App.home.heroArtist
            font: Theme.heroSub
            color: Theme.fullscreenSecondaryText
            elide: Text.ElideRight
        }

        Row {
            id: buttons

            topPadding: 12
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

            HeroMoreButton {
                onMenuRequested: (item, at) => content.menuRequested(item, at)
            }
        }
    }
}
