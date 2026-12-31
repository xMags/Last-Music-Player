import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The first row of the Podcasts page: its title, and the search by name.
RowLayout {
    id: head

    function focusSearch() {
        search.focusField()
    }

    height: 44
    spacing: 10

    AppText {
        Layout.fillWidth: true
        Layout.minimumWidth: implicitWidth
        text: qsTr("Podcasts")
        font: Theme.viewTitle
        color: Theme.fg
        Accessible.role: Accessible.Heading
    }

    SearchField {
        id: search

        Layout.fillWidth: true
        Layout.preferredWidth: 264
        Layout.maximumWidth: 264
        Layout.fillHeight: true
        placeholderText: qsTr("Search podcasts")
        query: App.podcasts.name
        onQueryCommitted: text => App.podcasts.find(text)
        onSubmitted: text => App.podcasts.find(text)
    }
}
