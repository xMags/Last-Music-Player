pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The topics to browse popular podcasts by (App.podcasts.topics).
Flow {
    id: topics

    signal chosen(string id)

    spacing: 8

    Repeater {
        model: App.podcasts.topics

        Chip {
            required property var modelData

            soft: true
            implicitHeight: 34
            text: modelData.name
            selected: modelData.selected
            Accessible.checkable: true
            Accessible.checked: modelData.selected
            onClicked: topics.chosen(modelData.id)
        }
    }
}
