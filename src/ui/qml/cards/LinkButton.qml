import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The accent text link of a section header (.section-link, styles.css
// 503-511): 12px semibold in the accent colour.
T.AbstractButton {
    id: link

    // An inline .button-link takes the text around it instead.
    property font labelFont: Theme.sectionLink
    property color labelColor: Theme.accentColor
    // On a coloured ground the accent may not show.
    property color focusColor: Theme.accentColor

    implicitWidth: label.implicitWidth
    implicitHeight: label.implicitHeight
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: AppText {
        id: label

        text: Direction.arrowed(link.text)
        font: link.labelFont
        color: link.labelColor
        elide: Text.ElideRight
    }

    background: FocusRing {
        shown: link.visualFocus
        controlRadius: 2
        border.color: link.focusColor
    }
}
