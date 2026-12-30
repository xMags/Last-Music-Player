import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// One setting on a card: its icon and words, and at the end its control, which is the row's
// child. `shown` is the row's own condition; a search may hide it too.
Item {
    id: row

    property string title: ""
    property string description: ""
    // The icon before the words (an Icons name), or none.
    property string iconName: ""
    // The description in the danger colour, for a failed load or save.
    property bool descriptionError: false
    // Other words a search finds the row by.
    property string keywords: ""
    property bool shown: true
    default property alias control: controlSlot.data

    width: parent ? parent.width : 0
    visible: shown && search.matches
    implicitHeight: Math.max(SettingsStyle.rowHeight, layout.implicitHeight + 2 * SettingsStyle.rowPadding)

    SettingsRowFace { row: row }

    SettingsSearchable {
        id: search

        row: row
        searchText: [row.title, row.description, row.keywords].join("\n")
    }

    RowLayout {
        id: layout

        anchors.fill: parent
        anchors.leftMargin: SettingsStyle.rowInset
        anchors.rightMargin: SettingsStyle.rowInset
        spacing: 16

        SettingsRowText {
            Layout.fillWidth: true
            title: row.title
            description: row.description
            iconName: row.iconName
            descriptionError: row.descriptionError
        }

        Item {
            id: controlSlot

            implicitWidth: childrenRect.width
            implicitHeight: childrenRect.height
        }
    }
}
