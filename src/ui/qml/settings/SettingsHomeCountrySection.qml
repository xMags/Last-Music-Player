import QtQuick
import LastMusicPlayer

// Whose artists Melometa's Home shows: the country of the internet
// connection, one the user picks, or the whole world.
SettingsSection {
    id: section

    readonly property var model: App.home.worldCountry

    iconName: "globe"
    title: qsTr("Region")

    SettingsRow {
        title: qsTr("Music region")
        iconName: "globe"
        description: qsTr("The music on Home. Automatic uses your approximate location.")

        CountryPicker {
            id: picker

            implicitHeight: 36
            implicitWidth: Math.max(200, implicitContentWidth + leftPadding + rightPadding)
            text: section.model.label
            choices: section.model.choices
            searchText: section.model.search
            background: SettingsPickerBox {
                picker: picker
            }
            onSearchEdited: text => section.model.search = text
            onChosen: code => section.model.choose(code)
        }
    }
}
