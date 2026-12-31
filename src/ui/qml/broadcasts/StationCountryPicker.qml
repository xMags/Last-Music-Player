import QtQuick
import LastMusicPlayer

// The country whose stations the Live radio page shows.
CountryPicker {
    id: country

    property real radius: Theme.radiusXl

    iconName: "globe"
    listName: qsTr("Countries")
    Accessible.name: qsTr("Country")
    text: App.stations.countryName
    choices: App.stations.countryChoices
    searchText: App.stations.countrySearch
    onSearchEdited: text => App.stations.countrySearch = text
    onChosen: code => App.stations.chooseCountry(code)

    background: ButtonSurface {
        radius: country.radius
        color: country.hovered ? Theme.hover : Theme.surface
        border.width: 1
        border.color: Theme.strokeStrong
        rippleEnabled: true
        focusShown: country.visualFocus
    }
}
