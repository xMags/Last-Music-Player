import QtQuick
import LastMusicPlayer

// One page of the Library. Its list scrolls on behind the bar, which blurs it, so nothing
// here is clipped and the first of it starts `topInset` down.
Item {
    // What scrolls here, so that Back finds its place again.
    property Flickable view: null
    // How much of the page's top the bar covers, and how far above the page it still blurs.
    readonly property int topInset: Theme.pageBarHeight
    readonly property int marginUnderBar: Theme.titleBarHeight
}
