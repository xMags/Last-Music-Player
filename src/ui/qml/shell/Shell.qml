pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The application frame (index.html 47-142; styles.css 241-248, 1175-1191,
// 1785-1819): the left sidebar running the full height above the player bar,
// the title strip beside it, the content panel, and the player bar along the
// bottom. The side panel opens at the end; the content makes room for it, or in a
// narrower window goes on behind it, cut off. App.layout decides the widths.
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
            Qt.callLater(() => App.searchBox.requestFocus())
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
        visible: !App.fullscreen.open || fullscreenPlayer.raised < 1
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
            // Ends where the side panel begins: the system backdrop shows only
            // where nothing is drawn.
            width: shell.width - sidebarSlot.width - sidePanel.width * sidePanel.reach
            height: shell.bodyHeight
            clip: true

            // Only the ground and a scrolled page's bar reach under the title strip;
            // Live radio's stage and a page with a picture go up to the window's top.
            Item {
                id: pagePlace

                readonly property bool fillsWindow: App.navigator.currentKind === Route.Stations
                    || PageHeadings.ground !== null
                readonly property int titleStrip: fillsWindow ? 0 : shell.titleHeight
                readonly property bool makesRoom: App.layout.panelBesidePage && sidePanel.open

                // Takes its new width at once, so that it is laid out once and not
                // on every step of the panel's slide.
                x: Direction.place(0, width, contentSlot.width)
                y: titleStrip
                width: shell.width - sidebarSlot.width - (makesRoom ? sidePanel.width : 0)
                height: contentSlot.height - y

                PageHost {
                    anchors.fill: parent
                    titleStrip: pagePlace.titleStrip
                    coveredEnd: pagePlace.makesRoom ? 0
                        : Math.max(windowStrip.visible ? windowStrip.buttonsWidth : 0,
                                   App.layout.panelBesidePage ? 0 : sidePanel.width * sidePanel.reach)
                }

                // A card's cover flying into the page it opened.
                SharedCover {
                    anchors.fill: parent
                    z: 10
                }
            }
        }

        // Up to the window's top; its own content starts below the window's buttons.
        SidePanel {
            id: sidePanel

            x: Direction.place(shell.width - width * reach, width, shell.width)
            width: App.layout.panelWidth
            height: shell.bodyHeight
            titleStrip: shell.titleHeight
        }

        PlayerBar {
            y: shell.bodyHeight
            width: shell.width
            height: Theme.playerBarHeight
        }
    }

    // Slides up over the window, and down again. It is let go once it is out of sight.
    Loader {
        id: fullscreenPlayer

        // 0 below the window, 1 over all of it.
        property real raised: App.fullscreen.open ? 1 : 0
        readonly property bool coversTitle: raised > 0.95

        y: (1 - raised) * height
        width: parent.width
        height: parent.height
        active: App.fullscreen.open || raised > 0
        enabled: App.fullscreen.open
        z: 90

        Behavior on raised {
            enabled: !Motion.reduced
            NumberAnimation { duration: Motion.playerSlide; easing: Motion.water }
        }

        source: "../player/FullscreenPlayer.qml"
    }

    TitleStrip {
        id: windowStrip

        x: fullscreenPlayer.coversTitle || Direction.mirrored ? 0 : sidebarSlot.width
        width: shell.width - (fullscreenPlayer.coversTitle ? 0 : sidebarSlot.width)
        visible: App.windowChrome.custom
        onDark: fullscreenPlayer.coversTitle || (overPicture && !sidePanel.open)

        readonly property bool overPicture: (PageHeadings.ground as PictureGround)?.lightCaptions ?? false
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
