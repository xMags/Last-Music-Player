import QtQuick
import LastMusicPlayer

// The language of the app's own texts: Windows' first language the app
// speaks until one is picked here, in effect after a restart.
SettingsRow {
    id: row

    title: qsTr("App language")
    iconName: "globe"
    description: App.language.needsRestart ? qsTr("Restart the app to use it")
                                           : qsTr("The language of menus, buttons and messages")

    Row {
        spacing: 8

        SettingsButton {
            visible: App.language.needsRestart
            text: qsTr("Restart now")
            onClicked: App.language.restartRequested()
        }

        CountryPicker {
            id: picker

            implicitHeight: 36
            implicitWidth: Math.max(200, implicitContentWidth + leftPadding + rightPadding)
            searchable: false
            listName: row.title
            Accessible.name: row.title
            text: App.language.label
            choices: App.language.choices
            background: SettingsPickerBox { picker: picker }
            onChosen: code => App.language.choose(code)
        }
    }
}
