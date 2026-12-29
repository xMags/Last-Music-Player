import QtQuick

// A visit lasts until the route changes, even if full screen covers the page.
Item {
    property bool current: false

    signal visitStarted()
    signal visitEnded()

    onCurrentChanged: {
        if (current)
            visitStarted()
        else
            visitEnded()
    }
}
