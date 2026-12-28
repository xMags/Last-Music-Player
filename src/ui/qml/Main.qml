import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// The main window. It starts hidden: the composition root takes over its
// frame and then shows it, so the system caption never flashes up.
ApplicationWindow {
    id: window

    // The reference window's first size (1346 by 874 device-independent
    // pixels), kept inside the work area; later runs restore the last one.
    width: Math.min(1346, Screen.desktopAvailableWidth)
    height: Math.min(874, Screen.desktopAvailableHeight)
    minimumWidth: 768
    minimumHeight: 560
    visible: false
    title: AppInfo.displayName
    // Reaches every page, and the popups, which live in this window.
    LayoutMirroring.enabled: Direction.mirrored
    LayoutMirroring.childrenInherit: true
    // See-through only once the system backdrop is confirmed on.
    color: App.windowChrome.backdropActive ? "transparent" : Theme.surface

    Loader {
        anchors.fill: parent
        sourceComponent: App.showGallery ? galleryPage : (App.firstRun.shown ? firstRun : shell)
    }

    Component {
        id: shell

        Shell {}
    }

    // The first start: signing in, or going on without an account.
    Component {
        id: firstRun

        FirstRunPage {}
    }

    // Started with --gallery: the design gallery below a full-width strip.
    Component {
        id: galleryPage

        Item {
            TitleStrip {
                id: strip

                width: parent.width
                visible: App.windowChrome.custom
                z: 2
            }

            Gallery {
                anchors.fill: parent
                anchors.topMargin: strip.visible ? strip.height : 0
            }
        }
    }
}
