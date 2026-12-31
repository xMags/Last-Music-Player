import QtQuick
import LastMusicPlayer

// How large the cards at the top of Home are for the room they have, in the row with the
// mixes and beside the shortcuts alike.
QtObject {
    id: sizes

    required property real width
    required property real spacing

    readonly property int inView: {
        if (width >= 1950)
            return 6
        if (width >= 1400)
            return 5
        if (width >= 1000)
            return 4
        return width >= 640 ? 3 : 2
    }
    readonly property real cardWidth: Math.max(0, (width - spacing * (inView - 1)) / inView)
    // Four by three, standing, but never so low that the words reach the cover.
    readonly property int cardHeight: Math.round(Math.max(290, cardWidth * 4 / 3))
    readonly property bool narrow: cardWidth < 200
    readonly property int titleSize: narrow ? 22 : 26
    // A song's name can be much longer than a mix's: smaller, two lines hold more of it.
    readonly property int songTitleSize: App.home.heroName.length > 18 ? 19 : titleSize
    readonly property int inset: narrow ? 16 : 18
}
