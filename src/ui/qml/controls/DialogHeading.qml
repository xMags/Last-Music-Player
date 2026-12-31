import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The top of a dialog: its title and, under it, what it is about.
ColumnLayout {
    id: heading

    property string title: ""
    property string text: ""
    property bool centred: false

    readonly property int alignment: centred ? Text.AlignHCenter : Text.AlignLeft

    spacing: 6

    AppText {
        Layout.fillWidth: true
        text: heading.title
        font: Theme.modalTitle
        lineHeight: Theme.lineHeightModalTitle
        lineHeightMode: Text.FixedHeight
        color: Theme.fg
        horizontalAlignment: heading.alignment
        wrapMode: Text.Wrap
        Accessible.role: Accessible.Heading
    }

    AppText {
        Layout.fillWidth: true
        visible: text !== ""
        text: heading.text
        font: Theme.modalDescription
        lineHeight: Theme.lineHeightModalDescription
        lineHeightMode: Text.FixedHeight
        color: Theme.fgSecondary
        horizontalAlignment: heading.alignment
        wrapMode: Text.Wrap
    }
}
