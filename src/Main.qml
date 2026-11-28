import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 960
    height: 700
    minimumWidth: 780
    minimumHeight: 620
    visible: true
    title: "inkctl"
    color: "#0e0e10"

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.roundedScale: theme.radius

    property bool helpVisible: false
    property bool confirmCleanVisible: false
    property bool confirmQuitVisible: false
    readonly property bool modalOpen: helpVisible || confirmCleanVisible || confirmQuitVisible

    function requestQuit() {
        if (backend.hasUnsavedOptions) {
            confirmQuitVisible = true
        } else {
            Qt.quit()
        }
    }

    function stateColor(state) {
        if (state === "idle") return "#34d399"
        if (state === "printing") return theme.accent
        if (state === "error") return "#f87171"
        return "#8e8e9c"
    }

    function stateLabel(state) {
        if (state === "idle") return qsTr("Idle")
        if (state === "printing") return qsTr("Printing")
        if (state === "error") return qsTr("Error")
        return qsTr("Unknown")
    }

    function optionLabel(key, fallback) {
        if (key === "PageSize") return qsTr("Paper Size")
        if (key === "MediaType") return qsTr("Print Quality")
        if (key === "Ink" || key === "ColorModel") return qsTr("Color Mode")
        return fallback
    }

    function choiceLabel(value) {
        switch (value) {
        case "PLAIN_HIGH": return qsTr("Plain – High")
        case "PLAIN_NORMAL": return qsTr("Plain – Normal")
        case "PMMATT_HIGH": return qsTr("Matte – High")
        case "PMMATT_NORMAL": return qsTr("Matte – Normal")
        case "PMPHOTO_HIGH": return qsTr("Photo – High")
        case "PMPHOTO_NORMAL": return qsTr("Photo – Normal")
        case "PMPHOTO_DRAFT": return qsTr("Photo – Draft")
        case "ENV_HIGH": return qsTr("Envelope – High")
        case "ENV_NORMAL": return qsTr("Envelope – Normal")
        case "COLOR": return qsTr("Color")
        case "MONO": return qsTr("Monochrome")
        default: return value
        }
    }

    function formatJobSize(bytes) {
        // Read translator.language so number separators re-render on language switch.
        void translator.language
        const kb = Math.max(0.1, bytes / 1024.0)
        return qsTr("%1 KB").arg(kb.toLocaleString(Qt.locale(), "f", 1))
    }

    function noticeMessage() {
        const kind = backend.noticeKind
        const detail = backend.noticeDetail
        if (kind === "nozzle_sent") {
            return detail.length > 0
                ? qsTr("Nozzle check sent to printer (%1).").arg(detail)
                : qsTr("Nozzle check sent to printer.")
        }
        if (kind === "clean_sent") {
            return detail.length > 0
                ? qsTr("Head cleaning started (%1). Wait until the Power light on the printer stops flashing.").arg(detail)
                : qsTr("Head cleaning started. Wait until the Power light on the printer stops flashing.")
        }
        if (kind === "testpage_sent") {
            return detail.length > 0
                ? qsTr("Test page queued (%1).").arg(detail)
                : qsTr("Test page queued.")
        }
        if (kind === "options_saved") {
            return qsTr("Saved print defaults for %1.").arg(detail)
        }
        if (kind === "job_cancelled") {
            return qsTr("Cancelled job %1.").arg(detail)
        }
        if (kind === "error") {
            return qsTr("Error: %1").arg(detail)
        }
        return ""
    }

    function noticeBorderColor() {
        if (backend.noticeType === "error") return "#ef4444"
        if (backend.noticeType === "warning") return "#f59e0b"
        if (backend.noticeType === "success") return "#10b981"
        return theme.accent
    }

    function noticeBgColor() {
        if (backend.noticeType === "error") return "#2b1416"
        if (backend.noticeType === "warning") return "#2b2110"
        if (backend.noticeType === "success") return "#102820"
        return "#1c1c24"
    }

    // Keyboard shortcuts
    Shortcut {
        sequences: ["?", "Shift+/"]
        context: Qt.ApplicationShortcut
        enabled: !confirmCleanVisible && !confirmQuitVisible
        onActivated: win.helpVisible = !win.helpVisible
    }
    Shortcut {
        sequence: "Escape"
        context: Qt.ApplicationShortcut
        enabled: win.modalOpen
        onActivated: {
            win.helpVisible = false
            win.confirmCleanVisible = false
            win.confirmQuitVisible = false
        }
    }
    Shortcut {
        sequence: "Q"
        context: Qt.ApplicationShortcut
        enabled: !win.modalOpen
        onActivated: win.requestQuit()
    }
    Shortcut {
        sequence: "N"
        context: Qt.ApplicationShortcut
        enabled: !win.modalOpen && !backend.busy
        onActivated: backend.runNozzleCheck()
    }
    Shortcut {
        sequence: "C"
        context: Qt.ApplicationShortcut
        enabled: !win.modalOpen && !backend.busy
        onActivated: win.confirmCleanVisible = true
    }
    Shortcut {
        sequence: "T"
        context: Qt.ApplicationShortcut
        enabled: !win.modalOpen && !backend.busy
        onActivated: backend.printTestPage()
    }
    Shortcut {
        sequence: "R"
        context: Qt.ApplicationShortcut
        enabled: !win.modalOpen && !backend.busy
        onActivated: backend.refresh()
    }
    Shortcut {
        sequence: "Space"
        context: Qt.ApplicationShortcut
        enabled: !win.modalOpen && !backend.busy
        onActivated: backend.refresh()
    }
    Shortcut {
        sequence: "W"
        context: Qt.ApplicationShortcut
        enabled: !win.modalOpen
        onActivated: backend.openWebConfig()
    }
    Shortcut {
        sequence: "U"
        context: Qt.ApplicationShortcut
        enabled: !win.modalOpen
        onActivated: backend.openCupsAdmin()
    }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        id: root
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 14

            // Header bar
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 64
                color: "#16161a"
                border.color: "#26262f"
                border.width: 1
                radius: theme.radius

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 14
                    spacing: 12

                    ColumnLayout {
                        spacing: 1

                        Label {
                            text: "inkctl"
                            font.pixelSize: 18
                            font.weight: Font.Bold
                            color: "#f4f4f6"
                        }

                        Label {
                            text: qsTr("Epson Wi-Fi Printer Utility")
                            font.pixelSize: 11
                            color: "#8e8e9c"
                        }
                    }

                    Item { Layout.preferredWidth: 4 }

                    ComboBox {
                        id: printerCombo
                        Layout.preferredWidth: 190
                        Layout.preferredHeight: 36
                        Material.roundedScale: theme.radius
                        model: backend.printers.length > 0 ? backend.printers : [qsTr("No printers found")]
                        enabled: backend.printers.length > 0 && !backend.busy
                        currentIndex: {
                            const idx = backend.printers.indexOf(backend.selectedPrinter)
                            return idx >= 0 ? idx : 0
                        }
                        onActivated: function(index) {
                            if (index >= 0 && index < backend.printers.length) {
                                backend.selectPrinter(backend.printers[index])
                            }
                        }
                    }

                    // Live status badge
                    Rectangle {
                        implicitWidth: statusBadgeRow.implicitWidth + 20
                        implicitHeight: 32
                        color: "#1e1e25"
                        border.color: win.stateColor(backend.printerState)
                        border.width: 1
                        radius: theme.radius

                        RowLayout {
                            id: statusBadgeRow
                            anchors.centerIn: parent
                            spacing: 7

                            Rectangle {
                                width: 8
                                height: 8
                                radius: 4
                                color: win.stateColor(backend.printerState)
                            }

                            Label {
                                text: win.stateLabel(backend.printerState)
                                font.pixelSize: 12
                                font.weight: Font.Medium
                                color: "#f4f4f6"
                            }
                        }
                    }

                    BusyIndicator {
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                        running: backend.busy
                        visible: backend.busy
                    }

                    Item { Layout.fillWidth: true }

                    ActionButton {
                        text: qsTr("Refresh")
                        enabled: !backend.busy
                        onClicked: backend.refresh()
                    }

                    ActionButton {
                        text: "?"
                        implicitWidth: 38
                        leftPadding: 0
                        rightPadding: 0
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Shortcuts")
                        onClicked: win.helpVisible = !win.helpVisible
                    }
                }
            }

            // Inline notification banner
            Rectangle {
                id: noticeBanner
                Layout.fillWidth: true
                visible: backend.noticeKind.length > 0
                implicitHeight: noticeRow.implicitHeight + 18
                color: win.noticeBgColor()
                border.color: win.noticeBorderColor()
                border.width: 1
                radius: theme.radius

                RowLayout {
                    id: noticeRow
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 10
                    spacing: 10

                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: win.noticeBorderColor()
                    }

                    Label {
                        text: win.noticeMessage()
                        font.pixelSize: 13
                        color: "#f4f4f6"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    ToolButton {
                        text: "×"
                        font.pixelSize: 16
                        onClicked: backend.clearNotice()
                    }
                }
            }

            // Main two-column workspace
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 14

                // Left column: Maintenance + Print Queue
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 54
                    spacing: 14

                    // Maintenance card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: maintCol.implicitHeight + 32
                        color: "#16161a"
                        border.color: "#26262f"
                        border.width: 1
                        radius: theme.radius

                        ColumnLayout {
                            id: maintCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 10

                            Label {
                                text: qsTr("Maintenance")
                                font.pixelSize: 15
                                font.weight: Font.DemiBold
                                color: "#f4f4f6"
                            }

                            // Action 1: Nozzle Check
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: Math.max(62, nozzleRow.implicitHeight + 18)
                                color: "#1d1d23"
                                border.color: "#2a2a34"
                                border.width: 1
                                radius: theme.radius

                                RowLayout {
                                    id: nozzleRow
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 12

                                    Rectangle {
                                        Layout.preferredWidth: 28
                                        Layout.preferredHeight: 28
                                        color: "#262630"
                                        border.color: theme.accent
                                        border.width: 1
                                        radius: Math.min(4, theme.radius)

                                        Label {
                                            anchors.centerIn: parent
                                            text: "N"
                                            font.pixelSize: 12
                                            font.weight: Font.Bold
                                            font.family: "monospace"
                                            color: theme.accent
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2

                                        Label {
                                            text: qsTr("Nozzle Check")
                                            font.pixelSize: 14
                                            font.weight: Font.Medium
                                            color: "#f4f4f6"
                                            Layout.fillWidth: true
                                        }

                                        Label {
                                            text: qsTr("Print an ESC/P2 nozzle test pattern over Wi-Fi")
                                            font.pixelSize: 12
                                            color: "#9898a6"
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }

                                    ActionButton {
                                        text: qsTr("Run")
                                        primary: true
                                        Layout.minimumWidth: 74
                                        enabled: !backend.busy && backend.selectedPrinter.length > 0
                                        onClicked: backend.runNozzleCheck()
                                    }
                                }
                            }

                            // Action 2: Head Cleaning
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: Math.max(62, cleanRow.implicitHeight + 18)
                                color: "#1d1d23"
                                border.color: "#2a2a34"
                                border.width: 1
                                radius: theme.radius

                                RowLayout {
                                    id: cleanRow
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 12

                                    Rectangle {
                                        Layout.preferredWidth: 28
                                        Layout.preferredHeight: 28
                                        color: "#262630"
                                        border.color: "#f59e0b"
                                        border.width: 1
                                        radius: Math.min(4, theme.radius)

                                        Label {
                                            anchors.centerIn: parent
                                            text: "C"
                                            font.pixelSize: 12
                                            font.weight: Font.Bold
                                            font.family: "monospace"
                                            color: "#f59e0b"
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2

                                        Label {
                                            text: qsTr("Head Cleaning")
                                            font.pixelSize: 14
                                            font.weight: Font.Medium
                                            color: "#f4f4f6"
                                            Layout.fillWidth: true
                                        }

                                        Label {
                                            text: qsTr("Flush clogged nozzles (consumes ink)")
                                            font.pixelSize: 12
                                            color: "#9898a6"
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }

                                    ActionButton {
                                        text: qsTr("Run")
                                        Layout.minimumWidth: 74
                                        enabled: !backend.busy && backend.selectedPrinter.length > 0
                                        onClicked: win.confirmCleanVisible = true
                                    }
                                }
                            }

                            // Action 3: Print Test Page
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: Math.max(62, testRow.implicitHeight + 18)
                                color: "#1d1d23"
                                border.color: "#2a2a34"
                                border.width: 1
                                radius: theme.radius

                                RowLayout {
                                    id: testRow
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 12

                                    Rectangle {
                                        Layout.preferredWidth: 28
                                        Layout.preferredHeight: 28
                                        color: "#262630"
                                        border.color: "#6b7280"
                                        border.width: 1
                                        radius: Math.min(4, theme.radius)

                                        Label {
                                            anchors.centerIn: parent
                                            text: "T"
                                            font.pixelSize: 12
                                            font.weight: Font.Bold
                                            font.family: "monospace"
                                            color: "#d4d4dc"
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2

                                        Label {
                                            text: qsTr("Print Test Page")
                                            font.pixelSize: 14
                                            font.weight: Font.Medium
                                            color: "#f4f4f6"
                                            Layout.fillWidth: true
                                        }

                                        Label {
                                            text: qsTr("Print the CUPS / Omarchy color test page")
                                            font.pixelSize: 12
                                            color: "#9898a6"
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }

                                    ActionButton {
                                        text: qsTr("Print")
                                        Layout.minimumWidth: 74
                                        enabled: !backend.busy && backend.selectedPrinter.length > 0
                                        onClicked: backend.printTestPage()
                                    }
                                }
                            }
                        }
                    }

                    // Print Queue card
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 130
                        color: "#16161a"
                        border.color: "#26262f"
                        border.width: 1
                        radius: theme.radius

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 10

                            RowLayout {
                                Layout.fillWidth: true

                                Label {
                                    text: qsTr("Print Queue")
                                    font.pixelSize: 15
                                    font.weight: Font.DemiBold
                                    color: "#f4f4f6"
                                    Layout.fillWidth: true
                                }

                                Rectangle {
                                    implicitWidth: queueCountLabel.implicitWidth + 14
                                    implicitHeight: 22
                                    color: "#22222a"
                                    border.color: "#32323d"
                                    border.width: 1
                                    radius: Math.min(4, theme.radius)

                                    Label {
                                        id: queueCountLabel
                                        anchors.centerIn: parent
                                        text: qsTr("%n jobs", "", backend.jobCount)
                                        font.pixelSize: 11
                                        color: "#c8c8d4"
                                    }
                                }
                            }

                            Item {
                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                Label {
                                    anchors.centerIn: parent
                                    visible: backend.jobCount === 0
                                    text: qsTr("No active print jobs")
                                    font.pixelSize: 13
                                    color: "#7a7a88"
                                }

                                ListView {
                                    id: jobsList
                                    anchors.fill: parent
                                    visible: backend.jobCount > 0
                                    clip: true
                                    spacing: 8
                                    model: backend.jobs

                                    delegate: Item {
                                        required property var modelData
                                        width: jobsList.width
                                        height: 58

                                        Rectangle {
                                            anchors.fill: parent
                                            color: "#1d1d23"
                                            border.color: "#2a2a34"
                                            border.width: 1
                                            radius: theme.radius

                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.leftMargin: 12
                                                anchors.rightMargin: 10
                                                spacing: 10

                                                ColumnLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 2

                                                    Label {
                                                        text: modelData.jobId
                                                        font.pixelSize: 13
                                                        font.weight: Font.Medium
                                                        color: "#f4f4f6"
                                                        elide: Text.ElideRight
                                                        Layout.fillWidth: true
                                                    }

                                                    Label {
                                                        text: modelData.user + " · " + win.formatJobSize(modelData.sizeBytes) + " · " + modelData.submitted
                                                        font.pixelSize: 11
                                                        color: "#8e8e9c"
                                                        elide: Text.ElideRight
                                                        Layout.fillWidth: true
                                                    }
                                                }

                                                ActionButton {
                                                    text: qsTr("Cancel")
                                                    enabled: !backend.busy
                                                    onClicked: backend.cancelJob(modelData.jobId)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Right column: Quick Print Options + Connections
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 46
                    spacing: 14

                    // Print Defaults card
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: defaultsCol.implicitHeight + 32
                        color: "#16161a"
                        border.color: "#26262f"
                        border.width: 1
                        radius: theme.radius
                        clip: true

                        ColumnLayout {
                            id: defaultsCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            Label {
                                text: qsTr("Print Defaults")
                                font.pixelSize: 15
                                font.weight: Font.DemiBold
                                color: "#f4f4f6"
                            }

                            Label {
                                visible: backend.options.length === 0
                                text: qsTr("No configurable options available")
                                font.pixelSize: 13
                                color: "#7a7a88"
                                Layout.fillWidth: true
                            }

                            Repeater {
                                model: backend.options

                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 10

                                    Label {
                                        text: win.optionLabel(modelData.key, modelData.displayName)
                                        font.pixelSize: 13
                                        color: "#b4b4c2"
                                        Layout.preferredWidth: 114
                                        elide: Text.ElideRight
                                    }

                                    ComboBox {
                                        id: optCombo
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 38
                                        Material.roundedScale: theme.radius
                                        enabled: !backend.busy
                                        model: modelData.choices
                                        displayText: win.choiceLabel(currentText)
                                        currentIndex: {
                                            const idx = modelData.choices.indexOf(modelData.pending)
                                            return idx >= 0 ? idx : 0
                                        }
                                        delegate: ItemDelegate {
                                            required property string modelData
                                            required property int index
                                            width: optCombo.width
                                            text: win.choiceLabel(modelData)
                                            highlighted: optCombo.highlightedIndex === index
                                        }
                                        onActivated: function(index) {
                                            if (index >= 0 && index < modelData.choices.length) {
                                                backend.setOptionValue(modelData.key, modelData.choices[index])
                                            }
                                        }
                                    }
                                }
                            }

                            Item { Layout.fillHeight: true }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Label {
                                    text: backend.hasUnsavedOptions ? qsTr("Unsaved changes") : ""
                                    font.pixelSize: 12
                                    color: theme.accent
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }

                                ActionButton {
                                    text: qsTr("Reset")
                                    visible: backend.hasUnsavedOptions
                                    enabled: !backend.busy
                                    onClicked: backend.resetPendingOptions()
                                }

                                ActionButton {
                                    text: qsTr("Save Defaults")
                                    primary: backend.hasUnsavedOptions
                                    enabled: backend.hasUnsavedOptions && !backend.busy
                                    onClicked: backend.saveOptions()
                                }
                            }
                        }
                    }

                    // Connections & Status Details card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: connCol.implicitHeight + 32
                        color: "#16161a"
                        border.color: "#26262f"
                        border.width: 1
                        radius: theme.radius

                        ColumnLayout {
                            id: connCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 10

                            Label {
                                text: qsTr("Connections")
                                font.pixelSize: 15
                                font.weight: Font.DemiBold
                                color: "#f4f4f6"
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Label {
                                    text: qsTr("CUPS Status")
                                    font.pixelSize: 11
                                    color: "#8e8e9c"
                                }

                                Label {
                                    text: backend.statusText.length > 0 ? backend.statusText : qsTr("No status reported")
                                    font.pixelSize: 12
                                    color: "#d4d4dc"
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Label {
                                    text: qsTr("Printer Web URL")
                                    font.pixelSize: 11
                                    color: "#8e8e9c"
                                }

                                Label {
                                    text: backend.webUrl
                                    font.pixelSize: 12
                                    font.family: "monospace"
                                    color: theme.accent
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                ActionButton {
                                    text: qsTr("Web Config") + " [W]"
                                    Layout.fillWidth: true
                                    onClicked: backend.openWebConfig()
                                }

                                ActionButton {
                                    text: qsTr("CUPS Admin") + " [U]"
                                    Layout.fillWidth: true
                                    onClicked: backend.openCupsAdmin()
                                }
                            }
                        }
                    }
                }
            }

            // Keyboard hints footer
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("N Nozzle · C Clean · T Test · R Refresh · W Web · ? Help · Q Quit")
                font.pixelSize: 12
                color: "#767684"
                elide: Text.ElideRight
            }
        }

        // Head cleaning confirmation modal
        Rectangle {
            anchors.fill: parent
            color: "#cc09090b"
            visible: win.confirmCleanVisible
            z: 90

            MouseArea {
                anchors.fill: parent
                onClicked: win.confirmCleanVisible = false
            }

            Rectangle {
                anchors.centerIn: parent
                width: Math.min(parent.width - 48, 450)
                implicitHeight: cleanDialogCol.implicitHeight + 44
                color: "#16161a"
                border.color: "#f59e0b"
                border.width: 1
                radius: theme.radius

                MouseArea { anchors.fill: parent }

                ColumnLayout {
                    id: cleanDialogCol
                    anchors.fill: parent
                    anchors.margins: 22
                    spacing: 14

                    Label {
                        text: qsTr("Confirm Head Cleaning")
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                        color: "#f4f4f6"
                        Layout.fillWidth: true
                    }

                    Label {
                        text: qsTr("Head cleaning consumes ink and takes 1–2 minutes. Wait until the Power light on the printer stops flashing before printing or turning it off.")
                        font.pixelSize: 13
                        color: "#c8c8d4"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Item { Layout.fillWidth: true }

                        ActionButton {
                            text: qsTr("Cancel")
                            onClicked: win.confirmCleanVisible = false
                        }

                        ActionButton {
                            text: qsTr("Run Cleaning")
                            primary: true
                            onClicked: {
                                win.confirmCleanVisible = false
                                backend.runHeadClean()
                            }
                        }
                    }
                }
            }
        }

        // Unsaved options quit confirmation modal
        Rectangle {
            anchors.fill: parent
            color: "#cc09090b"
            visible: win.confirmQuitVisible
            z: 95

            MouseArea {
                anchors.fill: parent
                onClicked: win.confirmQuitVisible = false
            }

            Rectangle {
                anchors.centerIn: parent
                width: Math.min(parent.width - 48, 430)
                implicitHeight: quitDialogCol.implicitHeight + 44
                color: "#16161a"
                border.color: "#2c2c35"
                border.width: 1
                radius: theme.radius

                MouseArea { anchors.fill: parent }

                ColumnLayout {
                    id: quitDialogCol
                    anchors.fill: parent
                    anchors.margins: 22
                    spacing: 14

                    Label {
                        text: qsTr("Unsaved Print Defaults")
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                        color: "#f4f4f6"
                        Layout.fillWidth: true
                    }

                    Label {
                        text: qsTr("You have unsaved print option changes. Quit anyway?")
                        font.pixelSize: 13
                        color: "#c8c8d4"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Item { Layout.fillWidth: true }

                        ActionButton {
                            text: qsTr("Keep Editing")
                            onClicked: win.confirmQuitVisible = false
                        }

                        ActionButton {
                            text: qsTr("Quit")
                            primary: true
                            onClicked: Qt.quit()
                        }
                    }
                }
            }
        }

        // Keyboard shortcuts overlay
        ShortcutOverlay {
            visible: win.helpVisible
            onCloseRequested: win.helpVisible = false
        }
    }
}
