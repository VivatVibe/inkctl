import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: overlay
    anchors.fill: parent
    color: "#cc09090b"
    visible: false
    z: 100

    signal closeRequested()

    MouseArea {
        anchors.fill: parent
        onClicked: overlay.closeRequested()
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 520)
        implicitHeight: contentCol.implicitHeight + 48
        color: "#16161a"
        border.color: "#2c2c35"
        border.width: 1
        radius: theme.radius

        MouseArea {
            anchors.fill: parent
        }

        ColumnLayout {
            id: contentCol
            anchors.fill: parent
            anchors.margins: 24
            spacing: 14

            RowLayout {
                Layout.fillWidth: true

                Label {
                    text: qsTr("Keyboard Shortcuts")
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    color: "#f4f4f6"
                    Layout.fillWidth: true
                }

                Label {
                    text: qsTr("Press Esc or ? to close")
                    font.pixelSize: 12
                    color: "#8e8e9c"
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: "#26262f"
            }

            Repeater {
                model: [
                    { key: "N", desc: qsTr("Run nozzle check") },
                    { key: "C", desc: qsTr("Run head cleaning (with confirmation)") },
                    { key: "T", desc: qsTr("Print CUPS test page") },
                    { key: "R", desc: qsTr("Refresh printer status & queue") },
                    { key: "W", desc: qsTr("Open printer web interface") },
                    { key: "U", desc: qsTr("Open CUPS printer page") },
                    { key: "?", desc: qsTr("Show or hide this help") },
                    { key: "Esc", desc: qsTr("Close dialog") },
                    { key: "Q", desc: qsTr("Quit inkctl") }
                ]

                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 12

                    Rectangle {
                        Layout.preferredWidth: 46
                        Layout.preferredHeight: 26
                        color: "#222229"
                        border.color: theme.accent
                        border.width: 1
                        radius: Math.min(4, theme.radius)

                        Label {
                            anchors.centerIn: parent
                            text: modelData.key
                            font.pixelSize: 12
                            font.weight: Font.Bold
                            font.family: "monospace"
                            color: theme.accent
                        }
                    }

                    Label {
                        text: modelData.desc
                        font.pixelSize: 14
                        color: "#e2e2e9"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
