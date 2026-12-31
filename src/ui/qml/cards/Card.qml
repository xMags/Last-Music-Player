pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A card of a grid or a shelf (.lib-card and .album-card, views.css
// 265-300 and styles.css 564-624): a square cover with large corners (a
// circle for an artist), the name and a line under it. The cover answers the
// pointer as every card does (CardFrame).
T.AbstractButton {
    id: card

    property string title: ""
    property string subtitle: ""
    // How many lines a long title may take.
    property int titleLines: 1
    // .album-date: a third line, 2px under, 11px tertiary (Listen Again).
    property string dateText: ""
    // A song card's address, for the download mark beside its name.
    property string remoteUrl: ""
    property url artworkUrl
    property string artworkId: ""
    // An artist: the cover is a circle and the text is centred.
    property bool round: false
    // Library's artist cards centre their text (.library-artist-card); a
    // catalogue artist card only rounds its cover.
    property bool centred: round
    property color titleColor: Theme.fg
    // Shows the "..." button on hover.
    property bool hasMenu: true
    // Long grids can keep the button, label and keyboard order without
    // holding a cover and its effects for every offscreen song.
    property bool coverActive: true

    readonly property HoverRise rise: HoverRise { lifted: pointer.hovered && card.enabled }

    signal menuRequested(point at, bool fromKeyboard)

    implicitWidth: 160
    implicitHeight: width + 12 + nameText.implicitHeight + metaText.implicitHeight
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: subtitle !== "" ? qsTr("%1, %2").arg(title).arg(subtitle) : title

    // A card without a menu ignores the right button and the Menu key too.
    Keys.onMenuPressed: {
        if (card.hasMenu)
            card.menuRequested(Qt.point(width / 2, width / 2), true)
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        enabled: card.hasMenu
        onTapped: eventPoint => card.menuRequested(eventPoint.position, false)
    }

    HoverHandler {
        id: pointer

        cursorShape: card.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    // Where the cover was, in case this opens a page whose header shows it
    // (the cover flight). Noted before the owner's handler navigates.
    onClicked: {
        if (card.artworkUrl.toString() !== "")
            App.coverFlight.notePress(cover.mapToItem(null, 0, 0, cover.width, cover.height), card.artworkUrl,
                                      card.artworkId !== "" ? card.artworkId : card.title,
                                      card.round)
    }

    contentItem: Item {
        Loader {
            id: cover

            width: card.width
            height: card.width
            active: card.coverActive || card.activeFocus

            // No "…" on the cover: on the desktop a card's actions open
            // with a right-click or the Menu key (.card-menu-button is
            // display: none, views.css 2085).
            sourceComponent: CardFrame {
                hovered: pointer.hovered
                rise: card.rise
                pointerAt: pointer.point.position
                radius: card.round ? width / 2 : Theme.radiusXl

                ArtTile {
                    anchors.fill: parent
                    radius: card.round ? width / 2 : Theme.radiusXl
                    source: card.artworkUrl
                    artworkId: card.artworkId !== "" ? card.artworkId : card.title
                }
            }

            FocusRing {
                transform: card.rise
                shown: card.visualFocus
                controlRadius: card.round ? width / 2 : Theme.radiusXl
            }
        }

        AppText {
            id: nameText

            anchors.left: parent.left
            y: cover.height + 12
            width: card.width - (cardMark.visible ? cardMark.width + 6 : 0)
            horizontalAlignment: card.centred ? Text.AlignHCenter : Text.AlignLeft
            text: card.title
            font: Theme.cardTitle
            lineHeight: Theme.lineHeightCardTitle
            lineHeightMode: Text.FixedHeight
            color: card.titleColor
            elide: Text.ElideRight
            wrapMode: card.titleLines > 1 ? Text.Wrap : Text.NoWrap
            maximumLineCount: card.titleLines
        }

        DownloadMark {
            id: cardMark

            x: Direction.place(Math.min(nameText.contentWidth, nameText.width) + 6, width, card.width)
            y: nameText.y + (nameText.height - height) / 2
            remoteUrl: card.remoteUrl
        }

        AppText {
            id: metaText

            y: nameText.y + nameText.height
            width: card.width
            visible: card.subtitle !== ""
            horizontalAlignment: card.centred ? Text.AlignHCenter : Text.AlignLeft
            text: Direction.parts(card.subtitle)
            font: Theme.cardSubtitle
            lineHeight: Theme.lineHeightCardSubtitle
            lineHeightMode: Text.FixedHeight
            color: Theme.fgSecondary
            elide: Text.ElideRight
        }

        AppText {
            y: metaText.y + metaText.height + 2
            width: card.width
            visible: card.dateText !== ""
            horizontalAlignment: card.centred ? Text.AlignHCenter : Text.AlignLeft
            text: card.dateText
            font: Theme.cardDate
            color: Theme.fgTertiary
            elide: Text.ElideRight
        }
    }

    // Arrives in the page cascade when the page has just opened.
    CascadeIn {
        target: card.contentItem
    }
}
