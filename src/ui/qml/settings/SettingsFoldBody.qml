import QtQuick

// The rows inside a SettingsFold. They find it by this type, as the fold's own file uses theirs.
Column {
    // A search found the open fold itself, so none of its rows hides.
    property bool showsAll: false
}
