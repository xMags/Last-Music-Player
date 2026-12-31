import QtQuick
import LastMusicPlayer

// A page whose list did not come: `title` says which, and a button asks again.
EmptyState {
    text: qsTr("Check your internet connection.")
    actionText: qsTr("Try again")
}
