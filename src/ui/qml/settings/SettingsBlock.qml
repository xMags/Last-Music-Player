import QtQuick
import LastMusicPlayer

// A card of Settings that is not a plain row (the theme tiles, the equalizer's bands): its
// content is its child. `shown` is its own condition, `keywords` is what a search finds it by.
Item {
    id: block

    property bool shown: true
    property string keywords: ""
    default property alias content: body.data

    width: parent ? parent.width : 0
    visible: shown && search.matches
    implicitHeight: body.childrenRect.height + 2 * SettingsStyle.blockPadding

    SettingsRowFace { row: block }

    SettingsSearchable {
        id: search

        row: block
        searchText: block.keywords
    }

    Item {
        id: body

        x: SettingsStyle.rowInset
        y: SettingsStyle.blockPadding
        width: parent.width - 2 * SettingsStyle.rowInset
        height: childrenRect.height
    }
}
