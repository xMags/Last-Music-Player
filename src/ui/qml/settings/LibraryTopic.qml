pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

SettingsGroup {
    id: topic

    readonly property var includedFormats: App.librarySettings.formats.filter(format => format.checked)

    // Downloads only where songs can be downloaded.
    title: App.capabilities.downloadSongs ? qsTr("Library and downloads") : qsTr("Library")

    SettingsSection {
        title: qsTr("Music folder")

        SettingsRow {
            title: qsTr("Music folder")
            iconName: "folder"
            description: App.librarySettings.folder !== "" ? App.librarySettings.folder : qsTr("No folder selected")

            Row {
                spacing: 8

                SettingsButton {
                    text: qsTr("Open")
                    enabled: App.librarySettings.folder !== ""
                    onClicked: App.librarySettings.openFolder()
                }

                SettingsButton {
                    text: qsTr("Change")
                    enabled: !App.librarySettings.scanning
                    onClicked: App.librarySettings.changeFolder()
                }
            }
        }

        SettingsFold {
            title: qsTr("File formats")
            iconName: "file-audio"
            description: qsTr("Included when scanning.")
            value: qsTr("%1 of %2").arg(topic.includedFormats.length).arg(App.librarySettings.formats.length)
            onToggled: open = !open

            SettingsBlock {
                keywords: App.librarySettings.formats.map(format => format.label).join("\n")

                Grid {
                    id: formats

                    width: parent.width
                    columns: Math.max(2, Math.floor(width / 130))

                    Repeater {
                        model: App.librarySettings.formats

                        SettingsTick {
                            required property var modelData

                            width: formats.width / formats.columns
                            text: modelData.label
                            checked: modelData.checked
                            onClicked: App.librarySettings.toggleFormat(modelData.extension)
                        }
                    }
                }
            }
        }

        SettingsRow {
            title: qsTr("Scan for new songs")
            iconName: "refresh"
            description: App.librarySettings.scanStatus !== "" ? App.librarySettings.scanStatus
                : qsTr("Finds songs added to the folder since the last scan.")

            Row {
                spacing: 16

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: App.librarySettings.scanning
                    width: 140
                    height: 3
                    radius: 1.5
                    color: SettingsStyle.controlBorder

                    Rectangle {
                        anchors.left: parent.left
                        width: parent.width * Math.max(0, App.librarySettings.scanProgress)
                        height: parent.height
                        radius: parent.radius
                        color: Theme.accentColor
                    }
                }

                SettingsButton {
                    visible: App.librarySettings.scanning
                    enabled: App.librarySettings.canCancel
                    text: qsTr("Cancel")
                    onClicked: App.librarySettings.cancelScan()
                }

                SettingsButton {
                    visible: !App.librarySettings.scanning
                    primary: true
                    text: qsTr("Scan now")
                    enabled: App.librarySettings.folder !== ""
                    onClicked: App.librarySettings.scan()
                }
            }
        }

        SettingsSwitchRow {
            shown: App.addons.melometaOn
            title: qsTr("Find missing covers")
            iconName: "sparkle"
            description: qsTr("Looks up covers and album names online by artist, album and song. Your music files aren't changed.")
            checked: App.librarySettings.findsMissingDetails
            onChangeRequested: value => App.librarySettings.findsMissingDetails = value
        }
    }

    SettingsSection {
        title: qsTr("Downloads")
        shown: App.capabilities.downloadSongs

        SettingsRow {
            title: qsTr("Downloaded songs")
            iconName: "download"
            description: App.offline.storedSummary

            SettingsButton {
                text: qsTr("Open")
                onClicked: App.navigator.openView(Route.Offline)
            }
        }

        SettingsRow {
            title: qsTr("Download folder")
            iconName: "folder-download"
            description: App.offline.folder

            SettingsButton {
                text: qsTr("Change")
                onClicked: App.offline.chooseFolder()
            }
        }

        SettingsSwitchRow {
            title: qsTr("Download Liked Songs")
            iconName: "heart"
            description: qsTr("Keep every song you like on this PC")
            checked: App.offline.autoLiked
            onChangeRequested: value => App.offline.autoLiked = value
        }

        SettingsSwitchRow {
            title: qsTr("Keep recently played songs")
            iconName: "history"
            description: qsTr("Songs you play are saved on this PC for later.")
            checked: App.offline.keepRecent
            onChangeRequested: value => App.offline.keepRecent = value
        }

        SettingsSwitchRow {
            title: qsTr("Download only on Wi-Fi")
            iconName: "wifi"
            description: qsTr("Wait for a connection that does not count against a data plan.")
            checked: App.offline.avoidMetered
            onChangeRequested: value => App.offline.avoidMetered = value
        }

        SettingsSwitchRow {
            title: qsTr("Download on battery")
            iconName: "battery"
            description: qsTr("Keep downloading when the PC is not plugged in.")
            checked: App.offline.onBattery
            onChangeRequested: value => App.offline.onBattery = value
        }
    }
}
