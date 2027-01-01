pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// Under the topics of Settings: the app's name and version, then its links.
Column {
    id: about

    spacing: 2

    component QuietText: AppText {
        font.family: SettingsStyle.family
        font.pixelSize: 13
        color: SettingsStyle.description
    }

    // A link; `detail` names who is behind it.
    component Link: SettingsButton {
        id: linkButton

        property string detail: ""

        link: true
        implicitHeight: 28
        Accessible.description: detail
        ToolTip.visible: detail !== "" && hovered
        ToolTip.text: detail
        ToolTip.delay: 500
    }

    AppText {
        text: AppInfo.displayName
        font.family: SettingsStyle.family
        font.pixelSize: 14
        font.weight: Font.DemiBold
        color: SettingsStyle.title
        Accessible.role: Accessible.Heading
    }

    QuietText {
        text: qsTr("Version %1").arg(AppInfo.version) + " · " + AppInfo.platform
        bottomPadding: 6
    }

    Link {
        id: copyVersion

        // "Copied" for two seconds after a click.
        property bool copied: false

        text: copied ? qsTr("Copied") : qsTr("Copy version")
        onClicked: {
            AppInfo.copyVersion()
            copied = true
            copiedTimer.restart()
        }

        Timer {
            id: copiedTimer

            interval: 2000
            onTriggered: copyVersion.copied = false
        }
    }

    Link {
        text: qsTr("Website")
        detail: "lastmusic.site"
        onClicked: Qt.openUrlExternally("https://lastmusic.site")
    }

    Link {
        text: qsTr("Where music information comes from")
        detail: qsTr("From MusicBrainz, ListenBrainz, the Cover Art Archive, Wikipedia and LRCLIB")
        onClicked: Qt.openUrlExternally("https://musicbrainz.org")
    }

    Link {
        text: qsTr("Where live radio comes from")
        detail: qsTr("From Radio Browser, a public directory that listeners keep up to date")
        onClicked: Qt.openUrlExternally("https://www.radio-browser.info")
    }

    // Not written yet.
    Link {
        text: qsTr("Licenses and credits")
        enabled: false
    }

    QuietText {
        width: parent.width
        topPadding: 6
        text: qsTr("Not affiliated with Emby, Jellyfin, Navidrome or Subsonic.")
        wrapMode: Text.WordWrap
    }
}
