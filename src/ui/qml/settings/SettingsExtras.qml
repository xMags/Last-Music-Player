import QtQuick
import LastMusicPlayer

// Lower settings groups. Each keeps its place while outside the viewport.
Column {
    id: groups

    spacing: 48

    SettingsGroup {
        id: lookGroup

        width: groups.width
        opacity: lookInView.inView ? 1 : 0
        title: qsTranslate("SettingsPage", "Look and language")

        SettingsAppearanceCard {
            width: parent.width
        }

        SettingsLanguagesSection {
            width: parent.width
            shown: App.capabilities.chooseRegion
        }

        SettingsHomeCountrySection {
            width: parent.width
            shown: App.home.worldCountry.offered
        }
    }

    SettingsGroup {
        id: connectionsGroup

        width: groups.width
        opacity: connectionsInView.inView ? 1 : 0
        title: qsTranslate("SettingsPage", "Connections")

        SettingsIntegrationsSection {
            width: parent.width
        }
    }

    SettingsGroup {
        id: dataGroup

        width: groups.width
        opacity: dataInView.inView ? 1 : 0
        title: qsTranslate("SettingsPage", "Privacy and data")
        note: qsTranslate("SettingsPage", "Everything that removes something, in one place, mildest first.")

        SettingsDataSection {
            width: parent.width
        }
    }

    SettingsGroup {
        id: aboutGroup

        width: groups.width
        opacity: aboutInView.inView ? 1 : 0
        title: qsTranslate("SettingsPage", "About")

        SettingsAboutCard {
            width: parent.width
        }
    }

    InViewWatch { id: lookInView; target: lookGroup }
    InViewWatch { id: connectionsInView; target: connectionsGroup }
    InViewWatch { id: dataInView; target: dataGroup }
    InViewWatch { id: aboutInView; target: aboutGroup }
}
