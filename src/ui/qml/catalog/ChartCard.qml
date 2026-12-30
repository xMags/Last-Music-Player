import LastMusicPlayer

// A chart's card: its picture with what it lists and its name.
PictureCard {
    id: card

    property url artSource
    property string name: ""
    property string kindLabel: ""

    artworkUrl: card.artSource
    artworkId: "chart:" + card.name
    title: card.name
    label: card.kindLabel
    hasMenu: true
}
