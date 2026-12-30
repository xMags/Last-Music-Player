pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The application frame (index.html 47-142; styles.css 241-248, 1175-1191,
// 1785-1819): the left sidebar running the full height above the player bar,
// the title strip beside it, the content panel, the queue rail, and the
// player bar along the bottom. App.layout decides the widths; below 1180px the
// rail opens over the content instead of taking a column.
//
// The full-screen player covers all of it; the page behind is hidden then,
// so neither the pointer nor Tab reaches it, while the title strip stays on
// top across the whole width (styles.css 2311-2322). F opens and closes the
// player, Escape closes it; neither acts while a text field has the keys.
// Space plays and pauses, Ctrl+Right and Ctrl+Left skip; these three leave
// the keys to a focused text field, button, slider, drop-down or popup.
// Ctrl+K opens Browse with the caret in its search field.
// Alt+Left and the mouse's back button go back a page (the browser Back the
// reference relies on), except while the full-screen player is open.
Item {
    id: shell

    readonly property int titleHeight: App.windowChrome.custom ? Theme.titleBarHeight : 0
    readonly property int bodyHeight: height - Theme.playerBarHeight
    readonly property bool railInColumn: App.layout.railDocked && App.layout.railOpen
    readonly property bool typing: Window.activeFocusItem instanceof TextInput || Window.activeFocusItem instanceof TextEdit
    // The welcome flow covers the shell: its keys and the Back button do not
    // reach the pages and the player underneath.
    readonly property bool covered: App.welcome.visible
    // Where keyboard focus was before the full-screen player opened.
    property Item focusBeforePlayer: null

    onWidthChanged: App.layout.windowWidth = width
    Component.onCompleted: App.layout.windowWidth = width

    // Read just before the player opens: once it is open it has taken focus
    // (its Loader's binding runs before any handler here), and while it
    // closes focus passes through the window itself.
    Connections {
        target: App.fullscreen

        function onAboutToOpen() {
            shell.focusBeforePlayer = shell.Window.activeFocusItem
        }

        function onOpenChanged() {
            if (!App.fullscreen.open && shell.focusBeforePlayer)
                shell.focusBeforePlayer.forceActiveFocus(Qt.OtherFocusReason)
        }
    }

    Shortcut {
        sequence: "F"
        enabled: !shell.typing && !shell.covered
        onActivated: App.fullscreen.toggle()
    }

    Shortcut {
        sequence: "Escape"
        enabled: App.fullscreen.open && !shell.typing
        onActivated: App.fullscreen.close()
    }

    // From a topic of Settings up to the list of them. An open menu or dialog closes first.
    Shortcut {
        sequence: "Escape"
        enabled: App.navigator.currentKind === Route.Settings && App.navigator.current.param("topic") !== ""
            && !App.fullscreen.open && !shell.typing && !shell.covered && !T.Overlay.overlay.visible
        onActivated: App.navigator.openSettings()
    }

    PlaybackKeyGuard {
        id: playbackKeys

        focusItem: shell.Window.activeFocusItem
    }

    Shortcut {
        sequence: "Space"
        enabled: !playbackKeys.blocked && !shell.covered
        onActivated: App.playerBar.togglePlay()
    }

    Shortcut {
        sequence: "Ctrl+Right"
        enabled: !playbackKeys.blocked && !shell.covered
        onActivated: App.playerBar.next()
    }

    Shortcut {
        sequence: "Ctrl+Left"
        enabled: !playbackKeys.blocked && !shell.covered
        onActivated: App.playerBar.previous()
    }

    // Ctrl+K: Browse, with the caret in its search field.
    Shortcut {
        sequence: "Ctrl+K"
        enabled: !App.fullscreen.open && !shell.covered
        onActivated: {
            if (App.navigator.currentKind !== Route.Browse)
                App.navigator.openView(Route.Browse)
            Qt.callLater(() => App.search.requestFocus())
        }
    }

    Shortcut {
        sequences: [StandardKey.Back]
        enabled: App.navigator.canGoBack && !App.fullscreen.open && !shell.covered
        onActivated: App.navigator.back()
    }

    // Sees only the back button; every other click passes through.
    MouseArea {
        anchors.fill: parent
        z: 1000
        acceptedButtons: Qt.BackButton
        enabled: App.navigator.canGoBack && !App.fullscreen.open && !shell.covered
        onClicked: App.navigator.back()
    }

    Item {
        id: page

        anchors.fill: parent
        visible: !App.fullscreen.open
        // What menus and dialog backdrops blur.
        Component.onCompleted: App.effects.windowBackdrop = page

        // The left sidebar: the full height of the body, beside the title strip.
        Sidebar {
            id: sidebarSlot

            x: Direction.place(0, width, shell.width)
            width: App.layout.sidebarWidth
            height: shell.bodyHeight
        }

        ContentPanel {
            id: contentSlot

            x: Direction.place(sidebarSlot.width, width, shell.width)
            width: shell.width - sidebarSlot.width - (shell.railInColumn ? App.layout.railWidth : 0)
            height: shell.bodyHeight
            besideRail: shell.railInColumn

            // Only the ground and a scrolled page's bar reach under the title strip;
            // Live radio's stage goes up to the window's top.
            Item {
                id: pagePlace

                readonly property int titleStrip: App.navigator.currentKind === Route.Stations ? 0 : shell.titleHeight

                anchors.fill: parent
                anchors.topMargin: titleStrip

                PageHost {
                    anchors.fill: parent
                    titleStrip: pagePlace.titleStrip
                    windowButtonsWidth: windowStrip.visible && !shell.railInColumn ? windowStrip.buttonsWidth : 0
                }

                // A card's cover flying into the page it opened.
                SharedCover {
                    anchors.fill: parent
                    z: 10
                }
            }
        }

        // The one rail: a column of the layout, or over the content in
        // narrower windows (moved into overlayRail). A single instance, as
        // only one of the two places ever shows it.
        RightRail {
            id: rail

            readonly property bool overlaid: !App.layout.railDocked

            // Over the content it keeps its own face.
            solid: overlaid
            parent: overlaid ? overlayRail : page
            x: overlaid ? 0 : Direction.place(shell.width - width, width, shell.width)
            y: overlaid ? 0 : shell.titleHeight
            width: overlaid ? overlayRail.width : App.layout.railWidth
            height: overlaid ? overlayRail.height : shell.bodyHeight - y
            // Over the content, overlayRail shows and hides it.
            visible: overlaid || shell.railInColumn
            tab: App.layout.railTab

            // border-left: 1px solid divider, over the content only.
            Rectangle {
                anchors.left: parent.left
                visible: rail.overlaid
                width: 1
                height: parent.height
                color: Theme.divider
            }
        }

        // The rail over the content in narrower windows: from the top of the
        // window down to the player bar, with a soft shadow to its left.
        // Fixed over everything, the title strip and its caption buttons
        // included (.sidebar-right: position fixed, top 0, z-index 80 over
        // the titlebar's 2), so its tabs are never cut.
        Item {
            id: overlayRail

            parent: shell
            x: Direction.place(shell.width - width, width, shell.width)
            y: 0
            width: App.layout.railOverlayWidth
            height: shell.bodyHeight
            visible: !App.layout.railDocked && App.layout.railOpen && !App.fullscreen.open
            z: 96

            AppRectangularShadow {
                anchors.fill: parent
                offset.x: Direction.mirrored ? 12 : -12
                blur: 36
                color: Theme.railShadow
            }
        }

        PlayerBar {
            y: shell.bodyHeight
            width: shell.width
            height: Theme.playerBarHeight
        }
    }

    Loader {
        anchors.fill: parent
        active: App.fullscreen.open
        z: 90

        source: "../player/FullscreenPlayer.qml"
    }

    TitleStrip {
        id: windowStrip

        x: App.fullscreen.open || Direction.mirrored ? 0 : sidebarSlot.width
        width: shell.width - (App.fullscreen.open ? 0 : sidebarSlot.width)
        visible: App.windowChrome.custom
        overPlayer: App.fullscreen.open
        z: 95
    }

    // Started without reaching the account service (main.ts startOffline):
    // say so once and open the Offline page, where downloaded songs play.
    // The saved library stays in place meanwhile.
    property bool offlineStartShown: false

    Connections {
        target: App.connectivity

        function onOfflineChanged() {
            if (!App.connectivity.offline || shell.offlineStartShown)
                return
            shell.offlineStartShown = true
            App.toasts.show(qsTr("You're offline. Downloaded songs still play."))
            if (App.navigator.currentKind !== Route.Offline)
                App.navigator.openView(Route.Offline)
        }
    }

    // A new account's welcome flow, over everything but the title strip.
    Loader {
        anchors.fill: parent
        active: App.welcome.visible
        z: 92

        source: "../welcome/WelcomeFlow.qml"
    }

    // New, rename and delete for playlists and albums (App.collections).
    CollectionDialogs {}

    // Asks for a playback source when Melometa is asked to play a song.
    PlaybackSourceDialog {}

    // The one-time history import question after signing in.
    HistoryImportDialog {}

    // The queue arc, heart burst and save motion, over everything.
    MotionLayer {
        anchors.fill: parent
        z: 150
    }

    // Toasts stack upwards from 104px above the window's bottom.
    ToastStack {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 104
        queue: App.toasts
        z: 100
    }
}
