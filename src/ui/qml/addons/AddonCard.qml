pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import LastMusicPlayer

// An addon: what it does beside a picture, and its switch. Switched off or paused, the
// card is grey. Buttons put inside it stand before the switch.
Item {
    id: card

    default property alias buttons: buttonRow.data
    required property string name
    // Under the name; the second part is never cut short.
    property string origin: qsTr("Built in")
    property string statusText: ""
    required property string sentence
    // What the user can do about a problem; empty while there is none.
    property string actionText: ""
    // What it brings: maps of `icon` and `label`.
    required property var abilities
    required property bool switchedOn
    // Another source is in use, so the switch does nothing.
    required property bool paused
    // The card's own colour, which is dark in both themes.
    required property color colour
    required property Component logo
    // Fills the end of the card and fades toward the words.
    required property Component picture

    readonly property bool quiet: !card.switchedOn
    readonly property color ink: AddonsStyle.cardInk
    readonly property color smallInk: Qt.alpha(card.ink, card.quiet ? 0.92 : 0.78)
    readonly property color fill: Theme.highContrast ? Theme.surface
        : card.quiet ? AddonsStyle.cardQuiet : card.colour
    readonly property int cornerRadius: 20
    readonly property int pictureWidth: 556
    readonly property int sideMargin: 30
    property int wordsWidth: 430
    // Beside the words, for the picture.
    readonly property real room: width - sideMargin - wordsWidth
    // How much of the end of the card the picture needs.
    property int pictureReach: pictureWidth
    // The abilities use the room that the picture leaves free.
    readonly property real abilitiesWidth: {
        const reach = pictureBox.visible ? card.pictureReach + 24 : 0
        const free = card.width - card.sideMargin - reach
        return Math.min(Math.max(card.wordsWidth, free), card.width - 2 * card.sideMargin)
    }
    // From this width on, the picture alone leaves the words readable.
    property int roomyWidth: 842
    readonly property int shadeInWidth: 160

    signal switchRequested(bool value)
    signal actionRequested()

    Accessible.role: Accessible.Grouping
    Accessible.name: name
    implicitHeight: Math.max(252, heading.implicitHeight + 22 + words.implicitHeight + 2 * 28)

    component Ability: Rectangle {
        id: ability

        required property string iconName
        required property string label

        implicitWidth: abilityRow.implicitWidth + 11 + 13
        implicitHeight: 32
        radius: 16
        color: Theme.highContrast ? "transparent" : card.quiet ? Qt.rgba(0, 0, 0, 0.16) : Qt.rgba(1, 1, 1, 0.14)
        border.width: 1
        border.color: Theme.highContrast ? Theme.stroke : Qt.rgba(1, 1, 1, 0.18)

        RowLayout {
            id: abilityRow

            anchors.left: parent.left
            anchors.leftMargin: 11
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            Icon {
                name: ability.iconName
                size: 16
                color: card.ink
            }

            AppText {
                text: ability.label
                font: Theme.chipLabel
                color: card.ink
            }
        }
    }

    component SmallPrint: AppText {
        font: Theme.viewSubtitle
        lineHeight: 20
        lineHeightMode: Text.FixedHeight
        color: card.smallInk
        horizontalAlignment: Text.AlignLeft
    }

    AppRectangularShadow {
        anchors.fill: parent
        visible: !Theme.highContrast
        offset.y: 14
        blur: 34
        radius: card.cornerRadius
        color: Qt.alpha(card.fill, 0.22)
    }

    Rectangle {
        anchors.fill: parent
        visible: Theme.highContrast
        radius: card.cornerRadius
        color: card.fill
        border.width: 1
        border.color: Theme.stroke
    }

    // The colour and the picture on it get their round corners together, or the colour
    // would show as a rim round the picture's.
    RoundedClip {
        anchors.fill: parent
        visible: !Theme.highContrast
        radius: card.cornerRadius

        Rectangle {
            anchors.fill: parent
            color: card.fill
        }

        Loader {
            id: pictureBox

            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            width: card.pictureWidth
            visible: !Theme.highContrast && card.width >= width
            clip: true
            active: visible
            sourceComponent: card.picture
            layer.enabled: card.quiet
            layer.effect: MultiEffect {
                saturation: -1
            }
        }

        // On a narrower card the words come nearer to the bright picture.
        Rectangle {
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            width: 560
            visible: pictureBox.visible && opacity > 0
            opacity: Math.max(0, Math.min(1, (card.roomyWidth - card.width) / card.shadeInWidth))
            rotation: Direction.mirrored ? 180 : 0
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: card.fill }
                GradientStop { position: 0.6; color: card.fill }
                GradientStop { position: 1; color: Qt.alpha(card.fill, 0) }
            }
        }
    }

    RowLayout {
        id: heading

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 28
        anchors.leftMargin: card.sideMargin
        anchors.rightMargin: card.sideMargin
        spacing: 18

        Item {
            Layout.preferredWidth: logoLoader.implicitWidth
            Layout.preferredHeight: logoLoader.implicitHeight

            AppRectangularShadow {
                anchors.fill: parent
                offset.y: 8
                blur: 20
                radius: AddonsStyle.logoRadius(width)
                color: Qt.rgba(0, 0, 0, 0.28)
            }

            Loader {
                id: logoLoader

                sourceComponent: card.logo
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            AppText {
                Layout.fillWidth: true
                text: card.name
                font: Theme.settingsHeading
                lineHeight: 38
                lineHeightMode: Text.FixedHeight
                color: card.ink
                horizontalAlignment: Text.AlignLeft
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                SmallPrint {
                    Layout.fillWidth: true
                    Layout.maximumWidth: Math.ceil(implicitWidth)
                    text: card.origin
                    elide: Text.ElideMiddle
                }

                SmallPrint {
                    visible: card.statusText !== ""
                    text: "·"
                    Accessible.ignored: true
                }

                SmallPrint {
                    visible: card.statusText !== ""
                    text: card.statusText
                }
            }
        }

        RowLayout {
            id: buttonRow

            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 5
            visible: children.length > 0
        }

        Rectangle {
            Layout.alignment: Qt.AlignTop
            implicitWidth: addonSwitch.implicitWidth + 2 * 7
            implicitHeight: addonSwitch.implicitHeight + 2 * 7
            radius: height / 2
            color: Theme.highContrast ? "transparent"
                : card.quiet ? Qt.rgba(0, 0, 0, 0.55) : Qt.alpha(Qt.darker(card.colour, 1.7), 0.72)

            SettingsSwitch {
                id: addonSwitch

                anchors.centerIn: parent
                checkable: false
                enabled: !card.paused
                checked: card.switchedOn
                onColor: card.ink
                onKnobColor: card.fill
                offColor: "transparent"
                offBorderColor: card.ink
                offKnobColor: card.ink
                focusColor: card.ink
                Accessible.role: Accessible.CheckBox
                Accessible.name: card.name
                Accessible.checkable: true
                Accessible.checked: checked
                onClicked: card.switchRequested(!checked)
            }
        }
    }

    ColumnLayout {
        id: words

        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: card.sideMargin
        anchors.bottomMargin: 28
        width: card.abilitiesWidth
        spacing: 16

        AppText {
            Layout.fillWidth: true
            Layout.maximumWidth: card.wordsWidth
            text: card.sentence
            font.family: Theme.fontText
            font.pixelSize: 17
            font.weight: Font.Medium
            lineHeight: 25
            lineHeightMode: Text.FixedHeight
            color: card.ink
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.Wrap
        }

        AddonCardButton {
            visible: card.actionText !== ""
            text: card.actionText
            ink: card.ink
            fill: card.fill
            Accessible.description: card.name
            onClicked: card.actionRequested()
        }

        Flow {
            Layout.fillWidth: true
            spacing: 8

            Repeater {
                model: card.abilities

                Ability {
                    required property var modelData

                    iconName: modelData.icon
                    label: modelData.label
                }
            }
        }
    }
}
