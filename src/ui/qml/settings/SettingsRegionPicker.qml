import QtQuick
import LastMusicPlayer

// The account's music region, chosen in Settings and in the welcome flow.
CountryPicker {
    text: App.regionLanguages.regionLabel
    choices: App.regionLanguages.regionChoices
    searchText: App.regionLanguages.regionSearch
    ready: App.regionLanguages.hasRegions
    loading: App.regionLanguages.regionsLoading
    errorText: App.regionLanguages.regionError
    onSearchEdited: text => App.regionLanguages.regionSearch = text
    onChosen: code => App.regionLanguages.chooseRegion(code)
    onRetryRequested: App.regionLanguages.retryRegions()
}
