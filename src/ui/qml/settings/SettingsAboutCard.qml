import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// About: the app's logo, its name, version and platform with a button that
// copies them (for bug reports), then the website and the licences (not
// written yet, so that button waits). What removes data is in Privacy and
// data.
SettingsSection {
    id: section

    SettingsBlock {
        keywords: AppInfo.displayName + "\n" + qsTr("Version") + "\n" + qsTr("About")

        RowLayout {
            width: parent.width
            spacing: 16

            BrandMark {
                Layout.alignment: Qt.AlignVCenter
                size: 56
            }

            SettingsRowText {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                title: AppInfo.displayName
                titleSize: 16
                titleStrong: true
                description: qsTr("Version %1").arg(AppInfo.version) + " · " + AppInfo.platform
            }

            SettingsButton {
                id: copyButton

                // "Copied" for two seconds after a click.
                property bool copied: false

                Layout.alignment: Qt.AlignVCenter
                text: copied ? qsTr("Copied") : qsTr("Copy version")
                Accessible.name: qsTr("Copy version")
                onClicked: {
                    AppInfo.copyVersion()
                    copied = true
                    copiedTimer.restart()
                }

                Timer {
                    id: copiedTimer

                    interval: 2000
                    onTriggered: copyButton.copied = false
                }
            }
        }
    }

    SettingsRow {
        title: qsTr("Website")
        iconName: "globe"
        description: "lastmusic.site"

        SettingsButton {
            text: qsTr("Open")
            trailingIconName: "open"
            onClicked: Qt.openUrlExternally("https://lastmusic.site")
        }
    }

    SettingsRow {
        shown: App.source.addonsOffered
        title: qsTr("Music information in Melometa")
        iconName: "browse"
        description: qsTr("From MusicBrainz, ListenBrainz, the Cover Art Archive, Wikipedia and LRCLIB")

        SettingsButton {
            text: qsTr("Open MusicBrainz")
            trailingIconName: "open"
            onClicked: Qt.openUrlExternally("https://musicbrainz.org")
        }
    }

    SettingsRow {
        shown: App.source.addonsOffered
        title: qsTr("Live radio in Radiometa")
        iconName: "radio"
        description: qsTr("From Radio Browser, a public directory that listeners keep up to date")

        SettingsButton {
            text: qsTr("Open Radio Browser")
            trailingIconName: "open"
            onClicked: Qt.openUrlExternally("https://www.radio-browser.info")
        }
    }

    SettingsRow {
        title: qsTr("Licenses and credits")
        iconName: "scroll"
        description: qsTr("The open-source parts this app is built with")

        SettingsButton {
            text: qsTr("View")
            enabled: false
        }
    }
}
