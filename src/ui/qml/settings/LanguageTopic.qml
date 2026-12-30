import QtQuick
import LastMusicPlayer

// The app's language and the music region: the account's own, or the country Melometa's Home
// follows. With an account also the languages its recommendations keep to.
SettingsGroup {
    title: qsTr("Language and region")

    SettingsSection {
        SettingsAppLanguageRow {}

        SettingsRow {
            readonly property string failure: App.regionLanguages.regionError

            shown: App.capabilities.chooseRegion
            title: qsTr("Music region")
            iconName: "globe"
            description: failure !== "" ? failure : qsTr("Charts, new releases and catalog in Browse")
            descriptionError: failure !== ""

            SettingsRegionPicker {
                id: accountRegion

                implicitHeight: SettingsStyle.controlHeight
                implicitWidth: Math.max(200, implicitContentWidth + leftPadding + rightPadding)
                background: SettingsPickerBox { picker: accountRegion }
            }
        }

        SettingsRow {
            shown: App.home.worldCountry.offered
            title: qsTr("Music region")
            iconName: "globe"
            description: qsTr("The music on Home. Automatic uses your approximate location.")

            CountryPicker {
                id: homeCountry

                implicitHeight: SettingsStyle.controlHeight
                implicitWidth: Math.max(200, implicitContentWidth + leftPadding + rightPadding)
                text: App.home.worldCountry.label
                choices: App.home.worldCountry.choices
                searchText: App.home.worldCountry.search
                background: SettingsPickerBox { picker: homeCountry }
                onSearchEdited: text => App.home.worldCountry.search = text
                onChosen: code => App.home.worldCountry.choose(code)
            }
        }
    }

    SettingsLanguagesSection {
        shown: App.capabilities.chooseRegion
    }
}
