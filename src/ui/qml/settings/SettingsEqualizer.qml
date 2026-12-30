pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The equalizer: its preset, the ten bands and the preamp. Greyed, with the reason, while
// this version's audio engine cannot apply it (App.equalizer.applies).
SettingsFold {
    id: fold

    title: qsTr("Equalizer")
    iconName: "eq"
    description: App.equalizer.unavailableReason !== "" ? App.equalizer.unavailableReason
                                                        : qsTr("Shape the sound with a preset or the bands")
    faded: !App.equalizer.applies
    onToggled: open = !open

    SettingsSelectRow {
        title: qsTr("Preset")
        opacity: selectEnabled ? 1 : Theme.disabledOpacity
        selectEnabled: App.equalizer.applies
        choices: App.equalizer.presetNames
        currentIndex: App.equalizer.presetIndex
        onActivated: index => App.equalizer.choosePreset(index)
    }

    SettingsBlock {
        keywords: qsTr("Preamp")

        ColumnLayout {
            width: parent.width
            enabled: App.equalizer.applies
            opacity: enabled ? 1 : Theme.disabledOpacity
            spacing: 18

            // The bands, spread across with 8px at the ends.
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                spacing: 0
                // The bands run from low to high in every language.
                LayoutMirroring.enabled: false
                LayoutMirroring.childrenInherit: true

                Repeater {
                    model: App.equalizer.bands

                    ColumnLayout {
                        id: band

                        required property var modelData
                        required property int index

                        Layout.fillWidth: true
                        spacing: 8

                        // The track, and the knob at the gain (-12 to +12 dB).
                        // Both fill the band's width, so the bands share the
                        // row (a layout grows no wider than its parts allow).
                        Item {
                            Layout.fillWidth: true
                            implicitWidth: 16
                            implicitHeight: 96
                            Accessible.role: Accessible.Slider
                            Accessible.name: band.modelData.label
                            Accessible.description: band.modelData.valueText

                            readonly property real ratio: (band.modelData.gain + 12) / 24

                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 4
                                height: parent.height
                                radius: 2
                                color: SettingsStyle.controlBorder
                            }

                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 16
                                height: 16
                                radius: 8
                                color: Theme.accentColor
                                y: (parent.height - height) * (1 - parent.ratio)
                            }
                        }

                        AppText {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: band.modelData.label
                            font.family: SettingsStyle.family
                            font.pixelSize: 11
                            color: SettingsStyle.description
                        }
                    }
                }
            }

            // Preamp, at least 64px wide; the slider; the value, 44px; Reset.
            RowLayout {
                Layout.fillWidth: true
                spacing: 16

                AppText {
                    Layout.preferredWidth: Math.max(64, implicitWidth)
                    text: qsTr("Preamp")
                    font.family: SettingsStyle.family
                    font.pixelSize: 13
                    color: Theme.fgSecondary
                }

                AppSlider {
                    id: preamp

                    Layout.fillWidth: true
                    from: -12
                    to: 12
                    stepSize: 0.5
                    sourceValue: App.equalizer.preamp
                    trackColor: SettingsStyle.controlBorder
                    Accessible.name: qsTr("Preamp")
                    valueText: App.equalizer.preampText
                    onMoved: App.equalizer.setPreamp(preamp.value)
                }

                AppText {
                    Layout.preferredWidth: 44
                    horizontalAlignment: Text.AlignRight
                    text: App.equalizer.preampText
                    font.family: SettingsStyle.family
                    font.pixelSize: 12
                    color: SettingsStyle.description
                }

                SettingsButton {
                    text: qsTr("Reset")
                    onClicked: App.equalizer.reset()
                }
            }
        }
    }
}
