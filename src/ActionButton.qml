import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Button {
    id: control
    property bool primary: false

    implicitHeight: 36
    leftPadding: 14
    rightPadding: 14
    topPadding: 6
    bottomPadding: 6
    font.pixelSize: 13
    font.weight: Font.Medium
    Material.roundedScale: theme.radius

    contentItem: Text {
        text: control.text
        font: control.font
        color: !control.enabled
            ? "#6e6e7c"
            : control.primary
                ? theme.accentForeground
                : "#f4f4f6"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: theme.radius
        color: !control.enabled
            ? "#1e1e26"
            : control.primary
                ? (control.down ? Qt.darker(theme.accent, 1.15)
                   : control.hovered ? Qt.lighter(theme.accent, 1.08)
                   : theme.accent)
                : (control.down ? "#32323e"
                   : control.hovered ? "#2c2c37"
                   : "#23232c")
        border.width: 1
        border.color: !control.enabled
            ? "#2a2a34"
            : control.primary
                ? theme.accent
                : (control.hovered ? "#4a4a58" : "#363642")
    }
}
