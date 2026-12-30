import QtQuick
import LastMusicPlayer

// Settings that belong together: their cards, close under each other. `title` is not drawn,
// a search finds all of them by it. `shown` is the section's own condition.
Column {
    id: section

    property string title: ""
    property bool shown: true
    // A line under the cards saying how an action went, in the danger colour when it failed.
    property string feedback: ""
    property bool feedbackError: false
    default property alias rows: cards.data

    // The topic this section is in, found once it is placed.
    property SettingsGroup hostGroup: null
    readonly property bool searchForced: SettingsStyle.needle === ""
        || (section.title !== "" && SettingsStyle.matches(section.title))
        || (section.hostGroup !== null && section.hostGroup.searchForced)

    width: parent ? parent.width : 0
    visible: shown
    spacing: 8

    Component.onCompleted: {
        for (let up = section.parent; up; up = up.parent) {
            if (up instanceof SettingsGroup) {
                section.hostGroup = up as SettingsGroup
                return
            }
        }
    }

    Column {
        id: cards

        width: section.width
        spacing: SettingsStyle.cardGap
    }

    AppText {
        x: 4
        width: section.width - 2 * 4
        visible: section.feedback !== "" && cards.implicitHeight > 0
        text: section.feedback
        font: Theme.settingsFeedback
        lineHeight: Theme.lineHeightSettingsFeedback
        lineHeightMode: Text.FixedHeight
        color: section.feedbackError ? Theme.danger : Theme.accentColor
        wrapMode: Text.Wrap
        Accessible.role: Accessible.StaticText
    }
}
