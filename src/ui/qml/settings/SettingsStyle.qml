pragma Singleton

import QtQuick
import LastMusicPlayer

// The look of Settings, and its search. `query` is what the search field holds; a row shows
// while it matches, or while the section, topic or fold around it does.
QtObject {
    // A card, and one that is pressed as a whole.
    readonly property color card: Theme.surface
    readonly property color cardHover: Theme.mixSrgb(Theme.fg, Theme.surface, 0.035)
    readonly property color cardPressed: Theme.mixSrgb(Theme.fg, Theme.surface, 0.018)
    readonly property color cardBorder: Theme.mixSrgb(Theme.fg, Theme.surface, 0.1)
    readonly property color title: Theme.fg
    readonly property color description: Theme.mixSrgb(Theme.fgSecondary, Theme.fgTertiary, 0.26)
    // Buttons and dropdowns.
    readonly property color control: Theme.mixSrgb(Theme.fg, Theme.surface, 0.038)
    readonly property color controlHover: Theme.mixSrgb(Theme.fg, Theme.surface, 0.08)
    readonly property color controlBorder: Theme.mixSrgb(Theme.fg, Theme.surface, 0.146)
    // Text fields and the off switch sit on the page's own colour.
    readonly property color field: Theme.canvas
    readonly property color quiet: Theme.mixSrgb(Theme.fg, Theme.surface, 0.07)
    readonly property color off: Theme.mixSrgb(Theme.fg, Theme.surface, 0.316)
    // The button of what removes something.
    readonly property color dangerText: Theme.mixSrgb(Theme.danger, Theme.fg, 0.85)
    readonly property color dangerButton: Theme.mixSrgb(Theme.danger, Theme.surface, 0.04)
    readonly property color dangerButtonBorder: Theme.mixSrgb(Theme.danger, Theme.surface, 0.35)

    readonly property string family: Theme.fontText

    readonly property int columnWidth: 1000
    readonly property int cardRadius: 6
    readonly property int controlRadius: 4
    readonly property int controlHeight: 32
    // Between cards, and between the sections of a topic.
    readonly property int cardGap: 4
    readonly property int sectionGap: 28
    readonly property int rowHeight: 68
    readonly property int rowPadding: 12
    readonly property int rowInset: 18
    readonly property int blockPadding: 18
    readonly property int iconSize: 20
    // Where a row's words start when it has an icon.
    readonly property int iconInset: iconSize + 18

    property string query: ""
    readonly property string needle: query.trim().toLowerCase()

    function matches(text: string): bool {
        return needle === "" || text.toLowerCase().indexOf(needle) >= 0
    }
}
