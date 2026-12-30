import QtQuick
import LastMusicPlayer

// "Jump back in" as a card among others: the cover above, the words along the foot as on
// the mixes beside it, Play and the menu in the corners across. Radio is in the menu.
Item {
    id: content

    readonly property int gap: 14
    readonly property real coverSide: Math.round(height * 0.52)

    signal menuRequested(Item item, point at)

    HeroArt {
        x: Direction.place(0, width, content.width)
        width: content.coverSide
        height: content.coverSide
    }

    HeroMoreButton {
        x: Direction.place(content.width - width, width, content.width)
        onMenuRequested: (item, at) => content.menuRequested(item, at)
    }

    Column {
        id: words

        x: Direction.place(0, width, content.width)
        anchors.bottom: parent.bottom
        width: content.width - play.width - content.gap
        spacing: 4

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
            largestSize: 28
            room: content.height - content.coverSide - content.gap - eyebrow.implicitHeight
                - artist.implicitHeight - 2 * words.spacing
        }

        AppText {
            id: artist

            width: parent.width
            text: Direction.parts([App.home.heroVersion, App.home.heroArtist].filter(part => part !== "").join(" · "))
            font: Theme.heroSub
            color: Theme.fullscreenSecondaryText
            elide: Text.ElideRight
        }
    }

    HeroButton {
        id: play

        x: Direction.place(content.width - width, width, content.width)
        anchors.bottom: parent.bottom
        kind: HeroButton.Play
        round: true
        implicitHeight: 48
        iconName: "play"
        toolTip: qsTr("Play")
        Accessible.name: qsTr("Play %1 by %2").arg(App.home.heroTitle).arg(App.home.heroArtist)
        onClicked: App.home.playHero()
    }
}
