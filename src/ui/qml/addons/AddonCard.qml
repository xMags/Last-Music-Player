pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import LastMusicPlayer

// A playback addon: its logo, name, address and how it is, its
// switch, what it does, and a menu for the rest. Paused, the card is grey
// and its switch rests; the menu still works.
Rectangle {
    id: card

    property string title: ""
    required property string address
    required property int status
    required property list<string> abilities
    required property url logo
    property bool checked: false
    property bool paused: false
    // The app asks this one for a song before the others.
    required property bool askedFirst

    readonly property bool unreachable: status === PlaybackAddonModel.Unreachable
    readonly property bool wrongKey: status === PlaybackAddonModel.WrongKey

    signal switchRequested(bool value)
    signal retryRequested()
    signal keyChangeRequested()
    signal menuRequested(Item button, bool byKeyboard)

    implicitHeight: layout.implicitHeight + 2 * 19
    radius: AddonsStyle.cardRadius
    color: Theme.surface
    border.width: 1
    border.color: Theme.stroke
    Accessible.role: Accessible.Grouping
    Accessible.name: title

    component Ability: Rectangle {
        property alias text: label.text

        implicitWidth: label.implicitWidth + 2 * 10
        implicitHeight: 24
        radius: 12
        color: Theme.neutral

        AppText {
            id: label

            anchors.centerIn: parent
            font: Theme.navCount
            color: Theme.fgSecondary
        }
    }

    BoxShadow {
        z: -1
        anchors.fill: parent
        layers: Theme.shadowCard
        radius: card.radius
    }

    ColumnLayout {
        id: layout

        anchors.fill: parent
        anchors.margins: 19
        spacing: 18

        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            Item {
                Layout.preferredWidth: 84
                Layout.preferredHeight: 84

                AppRectangularShadow {
                    anchors.fill: parent
                    visible: !card.paused
                    offset.y: 6
                    blur: 16
                    radius: picture.radius
                    color: Qt.rgba(0, 0, 0, 0.16)
                }

                AddonLogo {
                    id: picture

                    anchors.fill: parent
                    source: card.logo
                    addonName: card.title
                    opacity: card.paused ? 0.55 : 1
                    layer.enabled: card.paused
                    layer.effect: MultiEffect {
                        saturation: -1
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 4
                spacing: 0

                AppText {
                    Layout.fillWidth: true
                    text: card.title
                    font.family: Theme.fontDisplay
                    font.pixelSize: 19
                    font.weight: Font.Bold
                    lineHeight: 26
                    lineHeightMode: Text.FixedHeight
                    color: card.paused ? AddonsStyle.quietText : Theme.fg
                    horizontalAlignment: Text.AlignLeft
                    elide: Text.ElideRight
                }

                AppText {
                    Layout.fillWidth: true
                    text: card.address
                    font: Theme.viewSubtitle
                    lineHeight: 20
                    lineHeightMode: Text.FixedHeight
                    color: AddonsStyle.quietText
                    horizontalAlignment: Text.AlignLeft
                    elide: Text.ElideMiddle
                }

                AddonStatusLine {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    status: card.status
                }
            }

            SettingsSwitch {
                Layout.alignment: Qt.AlignTop
                checkable: false
                enabled: !card.paused
                checked: card.checked
                Accessible.role: Accessible.CheckBox
                Accessible.name: card.title
                Accessible.checkable: true
                Accessible.checked: checked
                onClicked: card.switchRequested(!card.checked)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            // Takes all the room a taller card beside this one makes, so the
            // name and the switch stay at the top.
            Layout.maximumHeight: Number.POSITIVE_INFINITY
            spacing: 8

            Flow {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 8

                Repeater {
                    model: card.abilities

                    Ability {
                        required property string modelData

                        text: modelData
                    }
                }
            }

            AppText {
                visible: card.askedFirst && !card.unreachable && !card.wrongKey
                text: qsTr("Asked first")
                font: Theme.stripMeta
                color: AddonsStyle.quietText
            }

            LinkButton {
                visible: card.unreachable || card.wrongKey
                implicitHeight: 32
                topPadding: (height - implicitContentHeight) / 2
                labelFont: Theme.chipLabel
                text: card.wrongKey ? qsTr("Change key") : qsTr("Try again")
                Accessible.description: card.title
                onClicked: card.wrongKey ? card.keyChangeRequested() : card.retryRequested()
            }

            IconButton {
                id: more

                objectName: "addonMenuButton"
                iconName: "more"
                iconSize: 20
                Accessible.name: qsTr("More for %1").arg(card.title)
                onClicked: card.menuRequested(more, more.visualFocus)
            }
        }
    }
}
