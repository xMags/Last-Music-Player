import QtQuick
import LastMusicPlayer

// The menu of the playing song, opened by a right click anywhere on what this covers.
TrackMenus {
    id: menus

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => {
            if (App.playerBar.prepareMenu())
                menus.open(menus, eventPoint.position.x, eventPoint.position.y, false)
        }
    }
}
