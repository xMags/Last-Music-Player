pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Every chart of a Home row (catalog.ts renderChartList): Back, the CHARTS
// eyebrow and the row's title, then the charts as a grid of cards, as many
// columns as fit at 160px or more, 20px apart (.chart-card-grid). The
// charts come from Home's discovery (App.home).
Column {
    id: page

    // "explore" (the region's and the genres' charts), "cities" (city charts) or
    // "world" (those of the lists that fill Home).
    readonly property string section: App.navigator.current.param("section")
    readonly property string rowKey: section === "cities" ? "cityCharts"
                                   : section === "world" ? "top-charts" : "genreCharts"
    readonly property ChartCardModel charts: App.home.chartRow(page.rowKey)
    readonly property real gutter: Theme.contentGutter
    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane
    readonly property real inner: width - gutter - rightGutter

    leftPadding: Direction.mirrored ? rightGutter : gutter
    rightPadding: Direction.mirrored ? gutter : rightGutter
    // .catalog-page: padding 2px 0 40px.
    topPadding: 2
    bottomPadding: 40

    // .catalog-back: margin 16px 0 22px, 12.5px 650 in the accent.
    Item { width: 1; height: 16 }

    Item {
        width: page.inner
        height: back.height

        BackLink {
            id: back

            anchors.left: parent.left
            onClicked: App.navigator.back()
        }
    }

    Item { width: 1; height: 22 }

    // .view-header: padding 18px 0 22px.
    Column {
        width: page.inner
        topPadding: 18
        bottomPadding: 22

        AppText {
            anchors.left: parent.left
            bottomPadding: 4
            text: qsTr("CHARTS")
            font: Theme.eyebrow
            color: Theme.fgSecondary
        }

        SkeletonLine {
            width: parent.width
            visible: App.home.catalogSkeleton
            font: Theme.viewTitle
            barWidth: 260
            strong: true
        }

        AppText {
            id: title

            width: parent.width
            visible: !App.home.catalogSkeleton
            // Read again once the charts are here.
            text: App.home.catalogSkeleton ? "" : App.home.chartsTitle(page.rowKey)
            font: Theme.viewTitle
            color: Theme.fg
            elide: Text.ElideRight

            PageHeading {
                anchors.bottom: parent.bottom
                backLink: back
                title: title.text
                onBackClicked: App.navigator.back()
            }
        }
    }

    CompactEmptyState {
        width: page.inner
        visible: page.charts.count === 0 && !App.home.catalogSkeleton
        compact: false
        text: qsTr("These charts are unavailable.")
    }

    // margin-top: 8px.
    Item { width: 1; height: 8 }

    SkeletonGrid {
        width: page.inner
        visible: App.home.catalogSkeleton
        rowCount: 3
        rowGap: chartCards.spacing
        hasText: false
    }

    CardRows {
        id: chartCards

        width: page.inner
        model: page.charts

        delegate: ChartCard {
            id: chartCard

            required property int index
            required artSource
            required name
            required kindLabel

            width: chartCards.cardWidth
            height: chartCards.cardWidth
            onClicked: App.home.openChart(page.rowKey, chartCard.index)
            onMenuRequested: (at, fromKeyboard) => page.openChartMenu(chartCard, chartCard.index, at, fromKeyboard)
        }
    }

    function openChartMenu(card: Item, row: int, at: point, fromKeyboard: bool) {
        if (!App.home.prepareChartMenu(page.rowKey, row))
            return
        const place = card.mapToItem(page, at.x, at.y)
        chartMenu.openAt(place.x, place.y)
        chartMenu.keyboardActive = fromKeyboard
    }

    ActionMenu {
        id: chartMenu

        items: App.catalogItemMenu.menu
        onTriggered: itemId => App.catalogItemMenu.trigger(itemId)
    }
}
