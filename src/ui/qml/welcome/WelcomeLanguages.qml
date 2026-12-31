pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The welcome flow's first step: a search and the music region, then the languages in groups.
Column {
    id: step

    readonly property string query: App.welcome.languageQuery.trim()

    spacing: 32

    RowLayout {
        width: parent.width
        spacing: 12

        SearchField {
            Layout.fillWidth: true
            placeholderText: qsTr("Search languages")
            query: App.welcome.languageQuery
            onQueryEdited: text => App.welcome.languageQuery = text
        }

        SettingsRegionPicker {
            large: true
            caption: qsTr("Music region")
        }
    }

    ListNotLoaded {
        width: parent.width
        visible: App.welcome.languagesFailed
        iconName: "languages"
        title: qsTr("The languages didn't load")
        onActionClicked: App.welcome.reloadLanguages()
    }

    AppText {
        width: parent.width
        visible: App.welcome.languagesLoading || (step.query !== "" && groups.model.count === 0)
        topPadding: 40
        horizontalAlignment: Text.AlignHCenter
        text: App.welcome.languagesLoading ? qsTr("Loading languages…")
                                           : qsTr("No languages match “%1”.").arg(step.query)
        font: Theme.welcomeEmpty
        color: Theme.fgSecondary
        wrapMode: Text.Wrap
    }

    KeyedList {
        id: groups

        keyName: "id"
        rows: App.welcome.languageGroups
    }

    Repeater {
        model: groups.model

        Column {
            id: group

            required property string key
            readonly property var row: groups.byKey[key]

            width: step.width
            spacing: 12

            KeyedList {
                id: languages

                keyName: "code"
                rows: group.row.languages
            }

            AppText {
                width: parent.width
                text: group.row.label
                font: Theme.sectionTitle
                color: Theme.fg
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
            }

            Grid {
                id: tiles

                readonly property real tileWidth: (width - (columns - 1) * spacing) / columns

                width: parent.width
                columns: Math.max(1, Math.floor((width + spacing) / (200 + spacing)))
                spacing: 12

                Repeater {
                    model: languages.model

                    LanguageTile {
                        required property string key

                        width: tiles.tileWidth
                        language: languages.byKey[key]
                    }
                }
            }
        }
    }
}
