pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Settings: one continuous, centred column up to 820px wide, 32px from the
// top and 40px from the sides. The 30px title with the search box across
// from it, then the groups 48px apart: where the music comes from, playback
// and sound, library and downloads, look and language, connections, privacy
// and data, and About. Typing in the search box keeps only the rows, cards
// and groups that match.
RetainedPage {
    id: page

    implicitHeight: column.implicitHeight + 32 + 48

    onVisitStarted: {
        App.settingsAbout.refresh()
        App.source.countSongs()
        if (App.capabilities.chooseRegion) {
            App.regionLanguages.refresh()
        }
        // Home knows the countries, and may not have been opened yet.
        const canPickCountry = App.capabilities.discoverMusic || App.capabilities.serverTakesCountry
        if (canPickCountry && !App.home.worldCountry.offered) {
            App.home.refresh()
        }
    }

    // A search is for this visit to the page.
    onVisitEnded: {
        searchInput.clear()
        profile.resetEdit()
        if (signIn.item)
            (signIn.item as SignInDialog).close()
    }

    Connections {
        target: App
        enabled: page.current

        // Signing in while Settings is open loads the account's choices.
        function onSourceChanged() {
            if (App.capabilities.chooseRegion) {
                App.regionLanguages.refresh()
            }
        }
    }

    Connections {
        target: App.source
        enabled: page.current

        function onSignInRequested() {
            signIn.active = true
        }
    }

    Connections {
        target: App.navigator
        enabled: page.current

        // A search may be hiding the card. The scroll waits until the page,
        // which may have just been made, has placed its cards.
        function onAudioQualityRequested() {
            searchInput.text = ""
            Qt.callLater(page.scrollTo, qualityCard)
        }
    }

    Loader {
        id: signIn

        active: false
        sourceComponent: SignInDialog {
            Component.onCompleted: open()
            onClosed: signIn.active = false
        }
    }

    // Brings a group to the top of the page's scroll view, 24px under it.
    function scrollTo(target: Item) {
        if (!page.current)
            return
        for (let up = page.parent; up; up = up.parent) {
            if (up instanceof Flickable) {
                const view = up as Flickable
                const y = target.mapToItem(view.contentItem, 0, 0).y - 24
                view.contentY = Math.max(0, Math.min(y, view.contentHeight - view.height))
                return
            }
        }
    }

    Column {
        id: column

        width: Math.min(page.width - 2 * 40, 820)
        anchors.horizontalCenter: parent.horizontalCenter
        y: 32
        spacing: 28

        RowLayout {
            width: column.width
            spacing: 16

            AppText {
                Layout.fillWidth: true
                text: qsTr("Settings")
                font.family: SettingsStyle.family
                font.pixelSize: 30
                font.weight: Font.Bold
                color: SettingsStyle.title
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
            }

            // The search box: 40px high and round, up to 340px wide.
            Rectangle {
                Layout.preferredWidth: Math.min(340, column.width / 2)
                Layout.preferredHeight: 40
                radius: 20
                color: SettingsStyle.card
                border.width: 1
                border.color: searchInput.activeFocus ? Theme.accentColor : SettingsStyle.quiet

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    spacing: 10

                    Icon {
                        name: "browse"
                        size: 16
                        color: SettingsStyle.description
                    }

                    TextInput {
                        id: searchInput

                        Layout.fillWidth: true
                        font.family: SettingsStyle.family
                        font.pixelSize: 14
                        color: SettingsStyle.title
                        selectionColor: Theme.accentSoft
                        selectedTextColor: SettingsStyle.title
                        selectByMouse: true
                        clip: true
                        horizontalAlignment: Direction.mirrored ? TextInput.AlignLeft : undefined
                        Accessible.role: Accessible.EditableText
                        Accessible.name: qsTr("Search settings")
                        onTextChanged: SettingsStyle.query = text
                        Keys.onEscapePressed: event => {
                            if (searchInput.text === "") {
                                event.accepted = false
                                return
                            }
                            searchInput.text = ""
                        }

                        AppText {
                            anchors.fill: parent
                            visible: searchInput.text === ""
                            text: qsTr("Search settings")
                            font: searchInput.font
                            color: SettingsStyle.description
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                        }
                    }

                    IconButton {
                        visible: searchInput.text !== ""
                        iconName: "close"
                        shape: IconButton.Square
                        Accessible.name: qsTr("Clear search")
                        onClicked: searchInput.text = ""
                    }
                }

                HoverHandler {
                    cursorShape: Qt.IBeamCursor
                }

                TapHandler {
                    onTapped: searchInput.forceActiveFocus()
                }
            }
        }

        Column {
            id: groups

            width: column.width
            spacing: 48

            SettingsGroup {
                id: sourceGroup

                width: groups.width
                opacity: sourceInView.inView ? 1 : 0
                title: qsTr("Your music")
                note: qsTr("Where your songs, radio and podcasts come from.")

                Column {
                    width: parent.width
                    spacing: 12

                    MusicSources {
                        width: parent.width
                        onFilesRequested: page.scrollTo(libraryGroup)
                    }

                    SettingsSection {
                        width: parent.width

                        SettingsSwitchRow {
                            title: qsTr("Only play music on this PC")
                            iconName: "laptop"
                            description: qsTr("Pauses your addons and account until you turn it off")
                            keywords: qsTr("Offline")
                            checked: App.source.onlyThisPc
                            onChangeRequested: value => App.source.setOnlyThisPc(value)
                        }
                    }
                }

                SettingsProfileCard {
                    id: profile

                    width: parent.width
                    shown: App.settings.displayNameShown
                }
            }

            SettingsGroup {
                id: playbackGroup

                width: groups.width
                opacity: playbackInView.inView ? 1 : 0
                title: qsTr("Playback and sound")

                SettingsPlaybackSection {
                    width: parent.width
                }

                SettingsQualitySection {
                    id: qualityCard

                    width: parent.width
                    canChoose: App.capabilities.chooseLowQualityStreams
                    dataSaver: App.settings.dataSaver
                    quality: App.playerBar.quality
                    format: App.playerBar.qualityDetail
                    onDataSaverRequested: value => App.settings.dataSaver = value
                }

                SettingsEqualizerCard {
                    width: parent.width
                }
            }

            SettingsGroup {
                id: libraryGroup

                width: groups.width
                opacity: libraryInView.inView ? 1 : 0
                // Downloads only where songs can be downloaded.
                title: App.capabilities.downloadSongs ? qsTr("Library and downloads") : qsTr("Library")

                SettingsLibraryCard {
                    width: parent.width
                }

                SettingsDownloadsCard {
                    width: parent.width
                    shown: App.capabilities.downloadSongs
                }
            }

            // The first groups fill the viewport. Build the rest across
            // frames, finishing immediately if a search needs all the rows.
            Loader {
                width: groups.width
                asynchronous: SettingsStyle.needle === ""
                source: "SettingsExtras.qml"
            }
        }

        // A search that matches nothing.
        AppText {
            width: column.width
            visible: SettingsStyle.needle !== "" && !groups.visibleChildren.some(item => item.height > 0)
            text: qsTr("No settings match “%1”.").arg(SettingsStyle.query.trim())
            font.family: SettingsStyle.family
            font.pixelSize: 14
            color: SettingsStyle.description
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }

        // Each group is not drawn while it lies wholly outside the visible
        // part of the page; the watches sit beside the groups, not inside
        // them, so no card's own content changes.
        InViewWatch { id: sourceInView; target: sourceGroup }
        InViewWatch { id: playbackInView; target: playbackGroup }
        InViewWatch { id: libraryInView; target: libraryGroup }
    }
}
