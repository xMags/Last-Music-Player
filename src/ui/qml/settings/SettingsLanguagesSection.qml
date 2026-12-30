pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// Which languages recommendations keep to: found from listening, ticked by the user, or any.
// Then the welcome flow again, to pick languages and artists in one go.
SettingsSection {
    id: section

    readonly property var model: App.regionLanguages
    readonly property var modes: ["auto", "custom", "off"]
    readonly property bool automatic: section.model.mode === "auto"
    readonly property bool choosing: section.model.mode === "custom"

    title: qsTr("Region and languages")

    function namesOf(languages: var): string {
        return languages.map(language => language.name).join(", ")
    }

    function detectedLine(): string {
        if (section.model.detectError !== "")
            return section.model.detectError
        if (section.model.detected.length > 0) {
            const names = section.namesOf(section.model.detected)
            return section.model.detectedAgo !== "" ? names + " · " + qsTr("Updated %1").arg(section.model.detectedAgo) : names
        }
        if (section.model.detecting)
            return qsTr("Detecting your languages…")
        if (section.model.regionLanguages.length > 0)
            return qsTr("Not enough listening yet. Until then, recommendations keep to your region's languages:")
                + " " + section.namesOf(section.model.regionLanguages)
        return qsTr("Not enough listening yet. Keep playing and it will learn your languages.")
    }

    SettingsSelectRow {
        title: qsTr("Recommendation languages")
        iconName: "languages"
        description: section.model.mode === "off" ? qsTr("Recommendations include every language.")
            : qsTr("Autoplay, Home and similar artists keep to these. Search, charts, your library and playlists still show everything.")
        choices: [qsTr("Automatic"), qsTr("Choose"), qsTr("Off")]
        currentIndex: section.modes.indexOf(section.model.mode)
        onActivated: index => section.model.selectMode(section.modes[index])
    }

    SettingsRow {
        shown: section.automatic
        title: qsTr("Detected languages")
        iconName: "waveform"
        description: section.detectedLine()
        descriptionError: section.model.detectError !== ""

        SettingsButton {
            working: section.model.detecting
            // Faded while it runs, but it keeps the keyboard focus.
            opacity: section.model.detecting ? Theme.disabledOpacity : 1
            text: section.model.detecting ? qsTr("Detecting…") : qsTr("Detect again")
            onClicked: {
                if (!section.model.detecting)
                    section.model.detect()
            }
        }
    }

    SettingsFold {
        shown: section.choosing
        title: qsTr("Chosen languages")
        iconName: "check"
        description: section.model.chosen.length > 0 ? section.namesOf(section.model.chosen)
                                                     : qsTr("No languages chosen yet.")
        // Without any chosen the list stays open until one is.
        open: section.model.editorOpen
        onToggled: section.model.toggleEditor()

        SettingsBlock {
            ColumnLayout {
                id: editor

                readonly property bool ready: !section.model.catalogLoading && section.model.catalogError === ""
                    && !section.model.catalogEmpty

                width: parent.width
                spacing: 14

                RowLayout {
                    visible: section.model.catalogLoading
                    spacing: 8

                    SettingsSpinner {}

                    Hint {
                        text: qsTr("Loading languages…")
                    }
                }

                RowLayout {
                    visible: !section.model.catalogLoading && section.model.catalogError !== ""
                    spacing: 12

                    Hint {
                        error: true
                        text: section.model.catalogError
                    }

                    SettingsButton {
                        small: true
                        text: qsTr("Retry")
                        onClicked: section.model.retryCatalog()
                    }
                }

                Hint {
                    visible: !section.model.catalogLoading && section.model.catalogError === ""
                        && section.model.catalogEmpty
                    text: qsTr("No languages are available right now.")
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: editor.ready
                    spacing: 14

                    LanguageSearch {
                        Layout.fillWidth: true
                    }

                    Repeater {
                        model: section.model.groups

                        // .settings-language-group: the title over the list, 6px.
                        ColumnLayout {
                            id: group

                            required property var modelData

                            Layout.fillWidth: true
                            spacing: 6

                            AppText {
                                Layout.fillWidth: true
                                text: group.modelData.label.toUpperCase()
                                font: Theme.settingsLanguageGroup
                                lineHeight: Theme.lineHeightSettingsLanguageGroup
                                lineHeightMode: Text.FixedHeight
                                color: Theme.fgTertiary
                            }

                            // .settings-language-list: margin 0 -8px; columns of
                            // at least 190px filling the width, 2px by 12px apart.
                            Grid {
                                id: list

                                // From the editor's width, not the group's: the group
                                // is sized from this list, which would loop.
                                readonly property real span: editor.width + 16
                                readonly property int count: Math.max(1, Math.floor((span + 12) / (190 + 12)))

                                Layout.leftMargin: -8
                                Layout.rightMargin: -8
                                // Its width follows the editor's; asking for it
                                // as a minimum widened the editor, which widened
                                // this, without end.
                                Layout.minimumWidth: 0
                                Layout.preferredWidth: span
                                columns: count
                                rowSpacing: 2
                                columnSpacing: 12

                                Repeater {
                                    model: group.modelData.languages

                                    SettingsTick {
                                        required property var modelData

                                        width: (list.span - (list.count - 1) * list.columnSpacing) / list.count
                                        text: modelData.name
                                        detail: modelData.nativeName
                                        checked: modelData.checked === true
                                        refused: modelData.refused === true
                                        onClicked: {
                                            if (!refused || checked)
                                                section.model.toggleLanguage(modelData.code)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // .settings-language-empty: 13px, the tertiary colour.
                    AppText {
                        Layout.fillWidth: true
                        visible: section.model.groups.length === 0
                        text: qsTr("No languages match")
                        font: Theme.settingsLanguageText
                        color: Theme.fgTertiary
                    }

                    Hint {
                        Layout.fillWidth: true
                        visible: text !== ""
                        text: section.model.hint
                    }

                    // .settings-language-foot: the count and how it saves, at
                    // either end, 12px/17px.
                    Flow {
                        Layout.fillWidth: true
                        spacing: 16

                        AppText {
                            id: countLabel

                            text: section.model.countText
                            font: Theme.settingsRowDescription
                            lineHeight: Theme.lineHeightSettingsRowDescription
                            lineHeightMode: Text.FixedHeight
                            color: Theme.fgTertiary
                        }

                        AppText {
                            width: Math.max(implicitWidth, parent.width - (Direction.mirrored ? countLabel.width + 16 : x))
                            horizontalAlignment: Text.AlignRight
                            text: qsTr("Changes save as you tick")
                            font: Theme.settingsRowDescription
                            lineHeight: Theme.lineHeightSettingsRowDescription
                            lineHeightMode: Text.FixedHeight
                            color: Theme.fgTertiary
                        }
                    }
                }
            }
        }
    }

    SettingsRow {
        title: qsTr("Tune your recommendations")
        iconName: "sparkle"
        description: qsTr("Pick your languages and the artists you like in one go")

        SettingsButton {
            text: qsTr("Start")
            onClicked: App.welcome.openTune()
        }
    }

    // The flow saves on its own; once it closes the section shows what was picked there.
    Connections {
        target: App.welcome

        function onVisibleChanged() {
            if (!App.welcome.visible)
                section.model.refresh()
        }
    }

    // .settings-language-hint: 12px/17px, the tertiary or danger colour.
    component Hint: AppText {
        property bool error: false

        font: Theme.settingsRowDescription
        lineHeight: Theme.lineHeightSettingsRowDescription
        lineHeightMode: Text.FixedHeight
        color: error ? Theme.danger : Theme.fgTertiary
        wrapMode: Text.Wrap
    }

    // .settings-language-search: 36px, padded 0 12px, a stroke with a
    // stronger bottom edge that turns to the accent (with a 1px inset line)
    // while typing, the browse icon and a 13px field.
    component LanguageSearch: Rectangle {
        id: field

        implicitHeight: 36
        radius: Theme.radiusSm
        color: Theme.surfaceAlt
        border.width: 1
        border.color: Theme.stroke
        clip: true

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: input.activeFocus ? 2 : 1
            color: input.activeFocus ? Theme.accentColor : Theme.strokeStrong
        }

        Icon {
            id: glyph

            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            name: "browse"
            size: 14
            color: Theme.fgTertiary
        }

        T.TextField {
            id: input

            anchors.left: glyph.right
            anchors.leftMargin: 8
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            padding: 0
            horizontalAlignment: Direction.mirrored ? TextInput.AlignLeft : undefined
            verticalAlignment: TextInput.AlignVCenter
            font: Theme.settingsLanguageText
            color: Theme.fg
            selectionColor: Theme.accentSoft2
            selectedTextColor: Theme.fg
            placeholderText: qsTr("Search languages")
            placeholderTextColor: Theme.fgTertiary
            text: App.regionLanguages.search
            Accessible.name: qsTr("Search languages")
            onTextEdited: App.regionLanguages.search = text
            // Escape only clears the search here.
            Keys.onEscapePressed: event => {
                if (text === "") {
                    event.accepted = false
                    return
                }
                App.regionLanguages.search = ""
                event.accepted = true
            }
        }
    }
}
