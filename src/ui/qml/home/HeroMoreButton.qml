import QtQuick
import LastMusicPlayer

// Opens the menu of the song on the "Jump back in" card.
HeroButton {
    id: more

    signal menuRequested(Item item, point at)

    kind: HeroButton.More
    iconName: "more"
    toolTip: qsTr("More")
    Accessible.name: qsTr("More options for %1").arg(App.home.heroTitle)
    onClicked: {
        App.home.prepareHeroMenu()
        more.menuRequested(more, Qt.point(Direction.place(0, 0, more.width), more.height + 4))
    }
}
