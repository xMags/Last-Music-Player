import QtQuick
import LastMusicPlayer

// The settings of one topic. On the topic's own page the header names it; in a search its
// title stands over what was found. A search that finds the title shows everything here.
Column {
    id: group

    property string title: ""
    default property alias sections: stack.data

    readonly property bool searching: SettingsStyle.needle !== ""
    readonly property bool searchForced: !group.searching || SettingsStyle.matches(group.title)

    spacing: 8

    AppText {
        x: 2
        width: group.width - x
        // Told by height: `visible` would hide the sections from the count for good.
        visible: group.searching && stack.implicitHeight > 0
        text: group.title
        font.family: SettingsStyle.family
        font.pixelSize: 14
        font.weight: Font.DemiBold
        color: SettingsStyle.title
        elide: Text.ElideRight
        Accessible.role: Accessible.Heading
    }

    Column {
        id: stack

        width: group.width
        spacing: group.searching ? SettingsStyle.cardGap : SettingsStyle.sectionGap
    }
}
