pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// The left sidebar (index.html 72-93; styles.css 250-406): the brand row, the
// main views, Library with its pages, podcasts and live radio, Playlists with its own, a label
// while only this PC's music plays and the profile card. At 899px and below
// it is a 64px icon rail: labels and the profile text hide, the rows centre
// their icons and Library opens its pages as a menu.
GlassSurface {
    id: sidebar

    readonly property bool collapsed: App.layout.sidebarCollapsed
    // Library's pages stand below its row, further in, with smaller icons.
    readonly property int pageIndent: 32
    readonly property int pageIconSize: 18

    // The brand row: 56px high, padding 0 16px; centred when collapsed.
    Row {
        id: brand

        x: sidebar.collapsed ? (sidebar.width - width) / 2 : Direction.place(16, width, sidebar.width)
        height: 56
        spacing: 10

        BrandMark {
            anchors.verticalCenter: parent.verticalCenter
            size: 26
            playing: App.playerBar.playing
        }

        AppText {
            anchors.verticalCenter: parent.verticalCenter
            visible: !sidebar.collapsed
            text: AppInfo.displayName
            font: Theme.brandLabel
            color: Theme.fg
        }
    }

    // The scrolling middle: padding 16px 16px 8px (12px 8px 8px collapsed),
    // with no visible scroll bar.
    Flickable {
        id: scroller

        y: brand.height
        width: sidebar.width
        height: (thisPcOnly.visible ? thisPcOnly.y : profile.y) - 8 - y
        contentHeight: column.implicitHeight + column.y + (sidebar.collapsed ? 8 : 8)
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        WheelScroll { flickable: scroller }

        Column {
            id: column

            // Rows keep 2px above and below; neighbouring margins collapse
            // into one 2px gap, as block margins do in the design.
            x: sidebar.collapsed ? 8 : 16
            y: (sidebar.collapsed ? 12 : 16) + 2
            width: scroller.width - 2 * x
            spacing: 2

            Repeater {
                model: App.sidebar.navItems

                ViewRow { width: column.width }
            }

            NavItem {
                id: libraryIcon

                width: column.width
                visible: sidebar.collapsed
                text: qsTr("Library")
                active: App.sidebar.activeInLibrary
                collapsed: true
                menuOpen: libraryMenu.visible
                leading: Icon {
                    name: libraryIcon.active ? "nav-library-active" : "nav-library"
                    size: 22
                    color: libraryIcon.active ? Theme.accentColor : Theme.fg
                }
                onClicked: {
                    const place = libraryIcon.mapToItem(sidebar, Direction.place(libraryIcon.width + 8, 0, libraryIcon.width), 0)
                    libraryMenu.openAt(place.x, place.y)
                }
            }

            SidebarFold {
                width: column.width
                visible: !sidebar.collapsed
                title: qsTr("Library")
                iconName: "nav-library"
                activeIconName: "nav-library-active"
                open: App.sidebar.libraryOpen
                holdsActive: App.sidebar.activeInLibrary
                count: App.offline.waitingCount
                countLabel: qsTr("%1 downloading").arg(count)
                onToggled: App.sidebar.libraryOpen = !App.sidebar.libraryOpen

                Repeater {
                    model: App.sidebar.libraryItems

                    PageRow {
                        required property int kind
                        required property string label
                        required property string iconName

                        width: column.width
                        text: label
                        glyph: "nav-" + iconName
                        count: kind === Route.Offline ? App.offline.waitingCount : 0
                        countLabel: qsTr("%1 downloading").arg(count)
                        onClicked: App.sidebar.openLibraryPage(page)
                    }
                }
            }

            Repeater {
                model: App.sidebar.broadcastItems

                ViewRow { width: column.width }
            }

            SidebarFold {
                width: column.width
                title: qsTr("Playlists")
                iconName: "nav-playlists"
                collapsed: sidebar.collapsed
                open: App.sidebar.playlistsOpen
                holdsActive: App.sidebar.activePage !== "" && !App.sidebar.activeInLibrary
                addLabel: qsTr("New playlist")
                onToggled: App.sidebar.playlistsOpen = !App.sidebar.playlistsOpen
                onAddRequested: App.collections.requestCreatePlaylist()

                PageRow {
                    width: column.width
                    text: qsTr("All playlists")
                    page: "playlists"
                    glyph: "nav-grid"
                    iconSize: sidebar.collapsed ? 22 : sidebar.pageIconSize
                    onClicked: App.sidebar.openAllPlaylists()
                }

                SidebarPlaylistRow {
                    id: likedSongs

                    width: column.width
                    text: qsTr("Liked Songs")
                    liked: true
                    active: App.sidebar.activePage === "liked"
                    indent: sidebar.pageIndent - 4
                    collapsed: sidebar.collapsed
                    onClicked: App.sidebar.openLiked()
                    onMenuRequested: (at, fromKeyboard) =>
                        playlistMenu.openFor(likedSongs, at, fromKeyboard, "system", "smart-liked", likedSongs.text)
                }

                Repeater {
                    model: App.sidebar.playlists

                    SidebarPlaylistRow {
                        id: playlist

                        required property int index
                        required property string playlistId
                        required property string name

                        required coverStyle
                        required artworkUrl
                        required collage

                        width: column.width
                        text: name
                        active: App.sidebar.activePage === playlistId
                        indent: sidebar.pageIndent - 4
                        collapsed: sidebar.collapsed
                        onClicked: App.sidebar.openPlaylist(index)
                        onMenuRequested: (at, fromKeyboard) =>
                            playlistMenu.openFor(playlist, at, fromKeyboard, "playlist", playlist.playlistId, playlist.name)
                    }
                }
            }
        }
    }

    // One of the main views, or podcasts and live radio.
    component ViewRow: NavItem {
        id: viewRow

        required property int kind
        required property string label
        required property string iconName

        text: label
        active: kind === App.sidebar.activeKind
        collapsed: sidebar.collapsed
        leading: Icon {
            name: "nav-" + viewRow.iconName + (viewRow.active ? "-active" : "")
            size: 22
            color: viewRow.active ? Theme.accentColor : Theme.fg
        }
        onClicked: App.sidebar.openView(kind)
    }

    // A page of Library or Playlists.
    component PageRow: NavItem {
        id: pageRow

        required property string page
        required property string glyph
        property int iconSize: sidebar.pageIconSize

        active: App.sidebar.activePage === page
        collapsed: sidebar.collapsed
        indent: sidebar.pageIndent
        gap: 14
        leading: Icon {
            name: pageRow.glyph
            size: pageRow.iconSize
            color: pageRow.active ? Theme.accentColor : Theme.fg
        }
    }

    LibraryCardMenu {
        id: playlistMenu

        parent: sidebar
    }

    ActionMenu {
        id: libraryMenu

        items: App.sidebar.libraryMenu
        onTriggered: itemId => App.sidebar.openLibraryPage(itemId)
    }

    ThisPcOnlyLabel {
        id: thisPcOnly

        x: sidebar.collapsed ? 8 : 16
        y: profile.y - height - (sidebar.collapsed ? 8 : 14)
        width: sidebar.width - 2 * x
        visible: App.source.onlyThisPc
        collapsed: sidebar.collapsed
    }

    ProfileButton {
        id: profile

        // No account and no name of the user's own to show.
        readonly property bool isNobody: !App.source.signedIn && App.settings.displayName === ""

        x: sidebar.collapsed ? 8 : 16
        y: sidebar.height - height - 12
        width: sidebar.width - 2 * x
        name: isNobody ? qsTr("Settings") : App.profile.name
        plan: isNobody ? qsTr("Not signed in")
            : App.source.signedIn && App.source.customServer ? App.source.serviceName
            : App.profile.plan
        active: App.sidebar.activeKind === Route.Settings
        avatarUrl: App.profile.avatarUrl
        collapsed: sidebar.collapsed
        onClicked: App.navigator.openSettings()
    }
}
