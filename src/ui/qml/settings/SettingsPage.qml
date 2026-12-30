pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Settings: first the list of its topics, then one topic at a time (the route's "topic").
// Typing in the search field shows the settings that match, from every topic, in its place.
RetainedPage {
    id: page

    readonly property var topics: [
        { key: "accounts", title: qsTr("Accounts"), line: qsTr("Sign in and connect other services"),
          iconName: "person", source: "AccountsTopic.qml" },
        { key: "addons", title: qsTr("Addons"), line: qsTr("What finds and plays your music"),
          iconName: "nav-addons", source: "../addons/AddonsPage.qml" },
        { key: "playback", title: qsTr("Playback"), line: qsTr("Autoplay, sound quality and output"),
          iconName: "play", source: "PlaybackTopic.qml" },
        { key: "library", title: App.capabilities.downloadSongs ? qsTr("Library and downloads") : qsTr("Library"),
          line: qsTr("Your music folder and songs kept on this PC"), iconName: "folder", source: "LibraryTopic.qml" },
        { key: "appearance", title: qsTr("Appearance"), line: qsTr("Theme, colors and the player bar"),
          iconName: "palette", source: "AppearanceTopic.qml" },
        { key: "language", title: qsTr("Language and region"), line: qsTr("App language and the music you are shown"),
          iconName: "globe", source: "LanguageTopic.qml" },
        { key: "windows", title: qsTr("Discord and Windows"), line: qsTr("What others see, media keys and closing"),
          iconName: "window", source: "WindowsTopic.qml" },
        { key: "data", title: qsTr("Privacy and data"), line: qsTr("Clear, reset or delete what is kept here"),
          iconName: "lock", source: "DataTopic.qml" }
    ]
    readonly property string topic: page.current ? App.navigator.current.param("topic") : ""
    readonly property bool searching: SettingsStyle.needle !== ""

    // The addons bring a header of their own, with their button.
    readonly property bool hasOwnHeader: page.topic === "addons"

    implicitHeight: column.implicitHeight + 48

    function titleOf(key: string): string {
        const found = page.topics.find(topic => topic.key === key)
        return found !== undefined ? found.title : ""
    }

    function refreshRegions() {
        if (App.capabilities.chooseRegion)
            App.regionLanguages.refresh()
    }

    onTopicChanged: searchField.clear()
    onVisitStarted: {
        App.settingsAbout.refresh()
        page.refreshRegions()
        // Home knows the countries, and may not have been opened yet.
        const canPickCountry = App.capabilities.discoverMusic || App.capabilities.serverTakesCountry
        if (canPickCountry && !App.home.worldCountry.offered)
            App.home.refresh()
    }
    // A search is for this visit to the page.
    onVisitEnded: searchField.clear()

    Connections {
        target: App
        enabled: page.current

        // Signing in while Settings is open loads the account's choices.
        function onSourceChanged() {
            page.refreshRegions()
        }
    }

    Column {
        id: column

        readonly property real room: page.width - 2 * Theme.contentGutter - Theme.contentScrollLane

        x: Direction.place(Theme.contentGutter + Math.max(0, Math.round((room - width) / 2)), width, page.width)
        width: Math.min(room, SettingsStyle.columnWidth)

        SettingsHeader {
            width: column.width
            visible: !page.hasOwnHeader
            topic: page.titleOf(page.topic)

            SettingsSearchField {
                id: searchField

                visible: page.topic === ""
            }
        }

        Column {
            id: topicList

            width: column.width
            visible: page.topic === ""
            spacing: SettingsStyle.cardGap

            Repeater {
                model: page.topics

                SettingsTopicRow {
                    required property var modelData

                    // The addons have no settings of their own to find.
                    visible: !page.searching
                        || (modelData.key === "addons" && SettingsStyle.matches(title + "\n" + description))
                    title: modelData.title
                    description: modelData.line
                    iconName: modelData.iconName
                    onClicked: App.navigator.openSettings(modelData.key)
                }
            }
        }

        SettingsAbout {
            width: column.width
            visible: page.topic === "" && !page.searching
            topPadding: 34
        }

        Column {
            id: results

            // The topics built so far.
            property int ready: 0

            width: column.width
            visible: page.searching
            topPadding: topicList.implicitHeight > 0 ? spacing : 0
            spacing: 20

            Repeater {
                id: resultLoaders

                model: page.searching ? page.topics.filter(topic => topic.key !== "addons") : []

                Loader {
                    required property var modelData

                    width: results.width
                    asynchronous: true
                    source: modelData.source
                    onLoaded: results.ready += 1
                    Component.onDestruction: results.ready -= 1
                }
            }
        }

        AppText {
            width: column.width
            topPadding: 40
            visible: page.searching && results.ready === resultLoaders.count
                && topicList.implicitHeight === 0 && results.implicitHeight === 0
            text: qsTr("No settings match “%1”.").arg(SettingsStyle.query.trim())
            font.family: SettingsStyle.family
            font.pixelSize: 14
            color: SettingsStyle.description
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }

        Loader {
            width: column.width
            active: page.topic !== ""
            visible: active
            source: page.topics.find(topic => topic.key === page.topic)?.source ?? ""
        }
    }
}
