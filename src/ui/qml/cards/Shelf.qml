pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A horizontal row of cards with its heading (.row-scroll and .row-nav,
// styles.css 555-562 and 1046-1099): as many whole cards as fit, no scroll bar,
// and slim arrow buttons beside the covers that appear while the row is
// hovered and only where there is more to scroll to. The wheel and the
// arrows scroll it; a page of cards per arrow. However it is scrolled or
// resized, it comes to rest on whole cards. The row runs edge to edge:
// it reaches into the page's side gutter (`bleed`), so cards clip near the
// panel's edge rather than at the heading's, and a matching
// margin keeps the first card under the heading at rest. The clip
// leaves room above the cards (`overhang`) for a focus ring and below them
// (`underhang`) for the deeper shadow of a hovered card without text under it.
Column {
    id: shelf

    property string title: ""
    property string pill: ""
    // The title leads to all of it.
    property bool opensAll: false
    property var model
    property alias delegate: row.delegate
    // False keeps the cards unbuilt and shows skeleton cards in their place,
    // at the same height; a page sets it while the shelf waits its turn.
    property bool cardsBuilt: true
    // The cards are still being asked for: skeleton cards hold their places.
    property bool pending: false
    // So is the shelf's name; it has a heading all the same.
    property bool titlePending: false
    // The skeleton cards are round (artist shelves).
    property bool skeletonRound: false
    // Their text is centred, as Card.centred.
    property bool skeletonCentred: skeletonRound
    // The cards share the row's width, as many as fit at this width or more.
    property int minimumCardWidth: CardSizes.leastWidth(width)
    property int cardsInView:
        Math.max(2, Math.floor((width + cardSpacing) / (minimumCardWidth + cardSpacing)))
    readonly property real cardWidth: Math.max(0, (width - cardSpacing * (cardsInView - 1)) / cardsInView)
    // The next card starts just past the clip, so no edge of it shows at rest.
    readonly property int cardSpacing: bleed + 1
    // Covers are square unless this says otherwise.
    property int coverHeight: Math.ceil(cardWidth)
    // A card's height: the cover, 12px, then two lines of text.
    property int cardHeight: coverHeight + 12 + 22 + 18
    // A card of its own before the others, as wide as `leadCards` of them, and one after
    // them. The row never rests with the first half in view.
    property int leadCards: 0
    property Component leadCard: null
    property Component lastCard: null
    // How far the row reaches past each side, into the page's gutter.
    readonly property int bleed: 19
    // Between an arrow and the cover beside it.
    readonly property int arrowGap: 6
    // Room above the cards inside the clip, into the 16px under the heading.
    readonly property int overhang: 8
    // Room below the row, into the gap before the next one: with the row's
    // own 8px, past the end of Theme.shadowCardHover.
    readonly property int underhang: 28

    signal allRequested()

    spacing: 16

    // A shelf under a heading of its own (search results) has no header.
    SectionHeader {
        pill: shelf.pill
        width: shelf.width
        visible: shelf.title !== "" || shelf.titlePending
        pending: shelf.titlePending
        title: shelf.title
        opensAll: shelf.opensAll
        onAllRequested: shelf.allRequested()
    }

    Item {
        id: viewport

        width: shelf.width
        height: shelf.cardHeight + 8

        Loader {
            width: parent.width
            height: parent.height
            active: shelf.pending || !shelf.cardsBuilt
            sourceComponent: ShelfSkeleton {
                cardWidth: shelf.cardWidth
                coverHeight: shelf.coverHeight
                cardHeight: shelf.cardHeight
                cardSpacing: shelf.cardSpacing
                round: shelf.skeletonRound
                centred: shelf.skeletonCentred
                loading: shelf.pending
            }
        }

        // The clip: the row's width, taller by `overhang` and `underhang`.
        Item {
            x: -shelf.bleed
            y: -shelf.overhang
            width: viewport.width + 2 * shelf.bleed
            height: viewport.height + shelf.overhang + shelf.underhang
            clip: true

            ListView {
                id: row

                model: shelf.cardsBuilt && !shelf.pending ? shelf.model : null
                y: shelf.overhang
                width: parent.width
                height: viewport.height
                leftMargin: shelf.bleed
                rightMargin: shelf.bleed
                orientation: ListView.Horizontal
                spacing: shelf.cardSpacing
                boundsBehavior: Flickable.StopAtBounds
                // A finger drags the row, the mouse has the wheel and the arrows.
                acceptedButtons: Qt.NoButton
                reuseItems: true
                header: shelf.leadCards > 0 ? leadPlace : null
                footer: shelf.lastCard !== null ? endPlace : null

                Behavior on contentX {
                    id: glide

                    enabled: false
                    NumberAnimation { id: slide; duration: Motion.shelfGlide; easing: Motion.water }
                }

                // How many cards the row has scrolled past; kept while it is resized.
                property int cardsPassed: 0
                readonly property real cardStep: shelf.cardWidth + shelf.cardSpacing

                onModelChanged: cardsPassed = 0
                onCardStepChanged: Qt.callLater(keepPlace)
                onHeaderItemChanged: Qt.callLater(keepPlace)
                // Let go between two cards, by the touchpad or the wheel.
                onMovementEnded: showFrom(cardsBefore(), true)

                function firstPlace(): real {
                    const left = originX - leftMargin
                    return Direction.mirrored ? Math.min(left, rightPlace()) : left
                }

                function lastPlace(): real {
                    return Direction.mirrored ? rightPlace() : Math.max(firstPlace(), rightPlace())
                }

                // With the last pixel of the cards at the row's right edge. A mirrored row
                // starts there, also when its cards do not fill it.
                function rightPlace(): real {
                    return originX + contentWidth + rightMargin - width
                }

                function cardsBefore(): int {
                    const start = Direction.mirrored ? lastPlace() : firstPlace()
                    return Math.round(Math.abs(contentX - start) / cardStep)
                }

                // Counted in whole cards, so the row stops with none of them cut.
                function showFrom(card: int, glides: bool): void {
                    const cutsLead = card > 0 && card < shelf.leadCards
                    const first = !cutsLead ? card : 2 * card < shelf.leadCards ? 0 : shelf.leadCards
                    const place = Direction.mirrored ? lastPlace() - first * cardStep : firstPlace() + first * cardStep
                    const target = Math.max(firstPlace(), Math.min(place, lastPlace()))
                    const start = Direction.mirrored ? lastPlace() : firstPlace()
                    cardsPassed = Math.round(Math.abs(target - start) / cardStep)
                    glide.enabled = glides && !Motion.reduced
                    contentX = target
                    glide.enabled = false
                }

                function scrollPage(direction: int): void {
                    // Pressed again on the way: on from where the row is heading.
                    const from = slide.running ? cardsPassed : cardsBefore()
                    showFrom(from + direction * shelf.cardsInView, true)
                }

                function keepPlace(): void {
                    if (count === 0 || cardStep <= 0)
                        return
                    forceLayout()
                    showFrom(cardsPassed, false)
                }
            }
        }

        Component {
            id: leadPlace

            Item {
                width: shelf.leadCards * row.cardStep
                height: shelf.cardHeight

                Loader {
                    x: Direction.place(0, width, parent.width)
                    width: parent.width - shelf.cardSpacing
                    height: parent.height
                    sourceComponent: shelf.leadCard
                }
            }
        }

        Component {
            id: endPlace

            Item {
                width: row.cardStep
                height: shelf.cardHeight

                Loader {
                    x: Direction.place(shelf.cardSpacing, width, parent.width)
                    width: shelf.cardWidth
                    height: parent.height
                    sourceComponent: shelf.lastCard
                }
            }
        }

        // Where the row shows its arrows: also in the gutters, where they stand.
        Item {
            id: reach

            x: -Theme.contentGutter
            width: viewport.width + 2 * Theme.contentGutter
            height: viewport.height

            HoverHandler {
                id: hover
            }

            ShelfArrow {
                x: Direction.place(Theme.contentGutter - shelf.arrowGap - width, width, reach.width)
                y: (shelf.coverHeight - height) / 2
                hint: Direction.mirrored ? qsTr("Scroll right") : qsTr("Scroll left")
                pointsBack: true
                shown: hover.hovered && !(Direction.mirrored ? row.atXEnd : row.atXBeginning)
                onClicked: row.scrollPage(-1)
            }

            ShelfArrow {
                x: Direction.place(reach.width - Theme.contentGutter + shelf.arrowGap, width, reach.width)
                y: (shelf.coverHeight - height) / 2
                hint: Direction.mirrored ? qsTr("Scroll left") : qsTr("Scroll right")
                shown: hover.hovered && !(Direction.mirrored ? row.atXBeginning : row.atXEnd)
                onClicked: row.scrollPage(1)
            }
        }
    }
}
