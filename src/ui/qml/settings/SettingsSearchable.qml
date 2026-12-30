import QtQuick
import LastMusicPlayer

// Whether a search hides a row of Settings. While the page is searched a row shows when its
// section, its topic or the open fold around it matches, or when its own `searchText` does.
// Those are found once the row is placed.
QtObject {
    id: searchable

    required property Item row
    property string searchText: ""

    property SettingsSection hostSection: null
    property SettingsFoldBody hostFold: null
    readonly property bool matches: SettingsStyle.needle === ""
        || (searchable.hostSection !== null && searchable.hostSection.searchForced)
        || (searchable.hostFold !== null && searchable.hostFold.showsAll)
        || SettingsStyle.matches(searchable.searchText)

    Component.onCompleted: {
        for (let up = searchable.row.parent; up; up = up.parent) {
            if (up instanceof SettingsFoldBody)
                searchable.hostFold = up as SettingsFoldBody
            if (up instanceof SettingsSection) {
                searchable.hostSection = up as SettingsSection
                return
            }
        }
    }
}
