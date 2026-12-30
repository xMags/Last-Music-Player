import QtQuick
import LastMusicPlayer

// The name shown while no account is used: a field and Save, which lights up once the text
// differs from the saved name. An empty name is allowed.
SettingsRow {
    id: row

    // The name as last saved. The field is not bound to the setting: that signal fires for
    // every setting written, which would put the saved name over what is being typed.
    property string savedName: ""

    title: qsTr("Display name")
    iconName: "person"
    description: qsTr("Shown in the left panel")

    Component.onCompleted: {
        row.savedName = App.settings.displayName
        field.text = row.savedName
    }

    function save() {
        if (!App.settings.isDisplayNameEdit(field.text))
            return
        // Shows exactly what was saved, trimmed.
        const saved = App.settings.saveDisplayName(field.text)
        row.savedName = saved
        field.text = saved
    }

    Row {
        spacing: 8

        SettingsTextField {
            id: field

            maximumLength: 40
            placeholderText: qsTr("Listener")
            Accessible.name: row.title
            onAccepted: row.save()
        }

        SettingsButton {
            text: qsTr("Save")
            enabled: App.settings.isDisplayNameEdit(field.text)
            onClicked: row.save()
        }
    }

    Connections {
        target: App.settings

        function onPreferencesChanged() {
            const saved = App.settings.displayName
            if (saved === row.savedName)
                return
            row.savedName = saved
            field.text = saved
        }
    }
}
