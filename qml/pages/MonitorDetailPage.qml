import QtQuick 2.15
import QtQuick.Controls 2.15
import "../components"

Item {
    id: root

    property int slotIndex: 0
    property string title: "Channel 01"
    property string status: "empty"
    property string detail: "等待接入画面"
    property int revision: 0
    property bool connected: false
    property var logModel
    property var checkpointModel
    property var controller
    property bool showBackButton: false
    property bool showDetectionOverlays: true
    property string bottomPanelMode: "log"
    property string currentTimeText: ""
    property bool detectionPaused: false
    property bool settingsOpen: false
    property string rightTab: "sop"
    property real yieldRate: 98.2

    property real headerHeight: 64
    property real footerHeight: 30
    property real snapshotHeight: Math.max(142, Math.min(158, height * 0.18))
    property real mainTop: headerHeight + 14
    property real mainBottom: height - footerHeight - snapshotHeight - 12
    property real mainHeight: Math.max(360, mainBottom - mainTop)
    property real mainLeftMargin: Math.max(24, Math.min(36, width * 0.026))
    property real mainRightMargin: 16
    property real mainGap: 16
    property real rightWidth: Math.max(330, Math.min(380, width * 0.27))
    property real videoWidth: Math.max(520, width - mainLeftMargin - mainRightMargin - mainGap - rightWidth)
    property real productionHeight: Math.max(186, Math.min(202, mainHeight * 0.36))

    property var headerStats: [
        { label: "累计检测", value: "1284", color: "#111C2D", width: 66 },
        { label: "合格数量", value: "1262", color: "#059669", width: 66 },
        { label: "不良数量", value: "22", color: "#DC2626", width: 66 },
        { label: "平均周期", value: "8.4s", color: "#111C2D", width: 68 },
        { label: "良率达成", value: "98.2%", color: "#0053DB", width: 70 },
        { label: "实时帧率", value: "24.8", color: "#0053DB", width: 68 },
        { label: "SOP 置信度", value: detectionPaused ? "--" : "94.6%", color: "#2563EB", width: 78 },
        { label: "回放文件", value: "CAM_01_2026-07-08.mp4", color: "#0053DB", width: 116 }
    ]

    property var productionStats: [
        { label: "累计检测", value: "1284", color: "#111C2D", bg: "#F0F3FF", border: "#C3C6D7" },
        { label: "合格数量", value: "1262", color: "#059669", bg: "#ECFDF5", border: "#10B981" },
        { label: "不良数量", value: "22", color: "#DC2626", bg: "#FFF1F2", border: "#EF4444" },
        { label: "平均 CT", value: "8.4s", color: "#0053DB", bg: "#EEF4FF", border: "#2563EB" }
    ]

    property var sopSteps: [
        { no: "02", name: "清理区域/清洁度检测", result: "PASS", detail: "已完成 [0.9秒]" },
        { no: "03", name: "清理区域/清洁度检测", result: "NG", detail: "检测失败 / 不合格 (NG)" },
        { no: "04", name: "抓取物料及定位", result: "RUNNING", detail: "正在检测中..." },
        { no: "05", name: "包装防护性检测", result: "WAIT", detail: "" },
        { no: "06", name: "成品最终落位检测", result: "WAIT", detail: "" }
    ]

    signal backRequested()
    signal releaseRequested(int slotIndex)
    signal addCameraRequested(int slotIndex)
    signal mqttTestRequested(string message)

    function updateCurrentTimeText() {
        var now = new Date()
        root.currentTimeText = ("0" + now.getHours()).slice(-2) + ":" +
                               ("0" + now.getMinutes()).slice(-2) + ":" +
                               ("0" + now.getSeconds()).slice(-2)
    }

    function stateColor(value) {
        if (value === "PASS") {
            return "#10B981"
        }
        if (value === "NG") {
            return "#EF4444"
        }
        if (value === "RUNNING") {
            return "#2563EB"
        }
        return "#94A3B8"
    }

    function stateBackground(value) {
        if (value === "PASS") {
            return "#F0FDF8"
        }
        if (value === "NG") {
            return "#FFF5F5"
        }
        if (value === "RUNNING") {
            return "#EFF6FF"
        }
        return "#F8FAFC"
    }

    function stateLabel(value) {
        if (value === "PASS") {
            return "合格（PASS）"
        }
        if (value === "NG") {
            return "不合格（NG）"
        }
        if (value === "RUNNING") {
            return "检测中（ACTIVE）"
        }
        return "待检测"
    }

    function logTypeColor(type) {
        if (type === "ERROR") {
            return "#DC2626"
        }
        if (type === "AI" || type === "SUCCESS") {
            return "#059669"
        }
        if (type === "CAMERA" || type === "MQTT") {
            return "#2563EB"
        }
        return "#64748B"
    }

    function exportTimestampText() {
        var now = new Date()
        return now.getFullYear() + "-" +
               ("0" + (now.getMonth() + 1)).slice(-2) + "-" +
               ("0" + now.getDate()).slice(-2) + " " + root.currentTimeText
    }

    function exportLogContent() {
        var lines = [
            "设备信息：IP=192.168.1.104; 协议=RTSP/554; 核心计算=READY",
            "导出时间：" + root.exportTimestampText(),
            "",
            "时间\t等级\t内容"
        ]
        if (root.logModel) {
            for (var i = root.logModel.count - 1; i >= 0; --i) {
                var item = root.logModel.get(i)
                lines.push("[" + item.timeText + "]\t" + item.typeText + "\t" + item.messageText)
            }
        }
        return lines.join("\n") + "\n"
    }

    function exportLogs() {
        if (root.controller) {
            root.controller.exportTextFileWithDialog(root.exportLogContent())
        }
    }

    function clearLogs() {
        if (root.logModel) {
            root.logModel.clear()
        }
    }

    function submitMqttTest() {
        var message = mqttTestInput.text.trim()
        if (message.length > 0) {
            root.mqttTestRequested(message)
        }
    }

    function openDiagnostic(index, no, name, result, confidence, imageReady, imageSource) {
        if (result !== "PASS" && result !== "NG") {
            return
        }
        diagnosticDialog.slotIndex = index
        diagnosticDialog.slotNo = "SLOT " + no
        diagnosticDialog.stepName = name
        diagnosticDialog.result = result
        diagnosticDialog.confidence = confidence
        diagnosticDialog.imageReady = imageReady
        diagnosticDialog.imageSource = imageSource
        diagnosticDialog.timestamp = root.exportTimestampText()
        diagnosticDialog.visible = true
    }

    Timer {
        interval: 1000
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: root.updateCurrentTimeText()
    }

    Rectangle {
        anchors.fill: parent
        color: "#F9F9FF"
    }

    Rectangle {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: root.headerHeight
        color: "#FFFFFF"
        border.color: "#C3C6D7"
        z: 20

        Column {
            x: 20
            width: Math.min(330, parent.width * 0.25)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4

            Text {
                width: parent.width
                text: (root.slotIndex + 1) + "号视频通道  -  CAM " +
                      ("0" + (root.slotIndex + 1)).slice(-2)
                color: "#0053DB"
                font.family: "monospace"
                font.pixelSize: 15
                font.bold: true
                elide: Text.ElideRight
            }

            Text {
                width: parent.width
                text: "A号工位 | 1号装配线"
                color: "#434655"
                font.pixelSize: 14
                elide: Text.ElideRight
            }
        }

        Row {
            id: headerActions
            anchors.right: parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6

            Rectangle {
                width: 146
                height: 42
                radius: 5
                color: pauseMouse.pressed ? "#003EA8" : (pauseMouse.containsMouse ? "#125DD0" : "#004AC6")

                Row {
                    anchors.centerIn: parent
                    spacing: 9

                    LineIcon {
                        width: 16
                        height: 16
                        name: root.detectionPaused ? "play" : "pause"
                        iconColor: "#FFFFFF"
                    }

                    Text {
                        text: root.detectionPaused ? "恢复检测通道" : "暂停检测通道"
                        color: "#FFFFFF"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }

                MouseArea {
                    id: pauseMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.detectionPaused = !root.detectionPaused
                }
            }

            Rectangle {
                width: 38
                height: 38
                radius: 6
                color: bellMouse.containsMouse ? "#E7EEFF" : "transparent"

                LineIcon {
                    anchors.centerIn: parent
                    width: 19
                    height: 19
                    name: "bell"
                    iconColor: "#334155"
                }

                MouseArea {
                    id: bellMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.rightTab = "logs"
                }
            }

            Rectangle {
                width: 38
                height: 38
                radius: 6
                color: settingsMouse.containsMouse || root.settingsOpen ? "#E7EEFF" : "transparent"

                LineIcon {
                    anchors.centerIn: parent
                    width: 19
                    height: 19
                    name: "settings"
                    iconColor: "#334155"
                }

                MouseArea {
                    id: settingsMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.settingsOpen = !root.settingsOpen
                }
            }
        }

        Row {
            anchors.right: headerActions.left
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            height: 38
            spacing: 0

            Repeater {
                model: root.headerStats

                Item {
                    width: modelData.width
                    height: 38

                    Rectangle {
                        width: 1
                        height: 28
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        color: "#D8DCE8"
                    }

                    Column {
                        anchors.fill: parent
                        anchors.leftMargin: 6
                        anchors.rightMargin: 6
                        anchors.topMargin: 3
                        spacing: 3

                        Text {
                            width: parent.width
                            text: modelData.label
                            color: modelData.label === "SOP 置信度" ? "#0053DB" : "#64748B"
                            horizontalAlignment: Text.AlignHCenter
                            font.family: "monospace"
                            font.pixelSize: 8
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        Text {
                            width: parent.width
                            text: modelData.value
                            color: modelData.color
                            horizontalAlignment: Text.AlignHCenter
                            font.family: "monospace"
                            font.pixelSize: 9
                            font.bold: true
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: videoPanel
        x: root.mainLeftMargin
        y: root.mainTop
        width: root.videoWidth
        height: root.mainHeight
        radius: 7
        color: "#263143"
        border.color: "#737686"
        clip: true

        Image {
            anchors.fill: parent
            source: root.connected && root.controller
                    ? root.controller.frameSource(root.slotIndex, root.revision) : ""
            cache: false
            asynchronous: false
            fillMode: Image.PreserveAspectCrop
            visible: root.connected
        }

        Canvas {
            anchors.fill: parent
            visible: root.connected
            opacity: 0.22

            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                ctx.strokeStyle = "rgba(255,255,255,0.18)"
                ctx.lineWidth = 1
                for (var x = 20; x < width; x += 20) {
                    ctx.beginPath()
                    ctx.moveTo(x, 0)
                    ctx.lineTo(x, height)
                    ctx.stroke()
                }
                for (var y = 20; y < height; y += 20) {
                    ctx.beginPath()
                    ctx.moveTo(0, y)
                    ctx.lineTo(width, y)
                    ctx.stroke()
                }
            }
        }

        Rectangle {
            x: 24
            y: 22
            width: 150
            height: 96
            radius: 4
            color: "#D91E293B"
            border.color: "#C3C6D7"
            z: 8

            Column {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 5

                Row {
                    spacing: 6
                    LineIcon {
                        width: 13
                        height: 13
                        name: "camera"
                        iconColor: "#B4C5FF"
                    }
                    Text {
                        text: "CAM_01"
                        color: "#FFFFFF"
                        font.family: "monospace"
                        font.pixelSize: 10
                        font.bold: true
                    }
                }
                Text {
                    width: parent.width
                    text: root.connected ? "LIVE STREAMING | 正在监控" : "等待摄像头画面 (WAITING)"
                    color: "#C4C7C9"
                    font.pixelSize: 9
                    elide: Text.ElideRight
                }
                Rectangle {
                    width: parent.width
                    height: 1
                    color: "#596273"
                }
                Text {
                    text: "FPS: 24.8"
                    color: "#B4C5FF"
                    font.family: "monospace"
                    font.pixelSize: 8
                    font.bold: true
                }
                Text {
                    width: parent.width
                    text: "CAM_01_2026-07-08_13-45-25.mp4"
                    color: "#94A3B8"
                    font.family: "monospace"
                    font.pixelSize: 7
                    elide: Text.ElideRight
                }
            }
        }

        Column {
            anchors.centerIn: parent
            width: 280
            spacing: 15
            visible: !root.connected

            Text {
                width: parent.width
                text: "当前工位没有可用画面"
                color: "#D8E3FB"
                opacity: 0.82
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 16
            }

            Rectangle {
                width: 140
                height: 42
                anchors.horizontalCenter: parent.horizontalCenter
                radius: 4
                color: addCameraMouse.containsMouse ? "#24466F" : "transparent"
                border.color: "#2563EB"
                z: 10

                Row {
                    anchors.centerIn: parent
                    spacing: 8

                    LineIcon {
                        width: 16
                        height: 16
                        name: "camera"
                        iconColor: "#B4C5FF"
                    }
                    Text {
                        text: "添加摄像头"
                        color: "#DDE6FF"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }

                MouseArea {
                    id: addCameraMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.addCameraRequested(root.slotIndex)
                }
            }

            Text {
                width: parent.width
                text: "也可以双击画面区域配置 RTSP 通道"
                color: "#64748B"
                opacity: 0.45
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 12
            }
        }

        Rectangle {
            id: scanLine
            x: 0
            width: parent.width
            height: 2
            color: "#7A2563EB"
            visible: root.connected && !root.detectionPaused

            SequentialAnimation on y {
                running: scanLine.visible
                loops: Animation.Infinite
                NumberAnimation {
                    from: 0
                    to: Math.max(0, videoPanel.height - 2)
                    duration: 2300
                    easing.type: Easing.InOutSine
                }
                NumberAnimation {
                    from: Math.max(0, videoPanel.height - 2)
                    to: 0
                    duration: 2300
                    easing.type: Easing.InOutSine
                }
            }
        }

        Rectangle {
            id: trackingBox
            width: Math.min(190, videoPanel.width * 0.24)
            height: Math.min(132, videoPanel.height * 0.28)
            x: videoPanel.width * 0.28
            y: videoPanel.height * 0.34
            color: "#112563EB"
            border.color: "#3B82F6"
            border.width: 2
            visible: root.connected && !root.detectionPaused

            SequentialAnimation on x {
                running: trackingBox.visible
                loops: Animation.Infinite
                NumberAnimation { to: videoPanel.width * 0.30; duration: 1200; easing.type: Easing.InOutSine }
                NumberAnimation { to: videoPanel.width * 0.27; duration: 1500; easing.type: Easing.InOutSine }
            }

            SequentialAnimation on y {
                running: trackingBox.visible
                loops: Animation.Infinite
                NumberAnimation { to: videoPanel.height * 0.36; duration: 1500; easing.type: Easing.InOutSine }
                NumberAnimation { to: videoPanel.height * 0.33; duration: 1200; easing.type: Easing.InOutSine }
            }

            Rectangle {
                x: -2
                y: -22
                width: 150
                height: 20
                color: "#2563EB"

                Row {
                    anchors.centerIn: parent
                    spacing: 6
                    LineIcon {
                        width: 11
                        height: 11
                        name: "refresh"
                        iconColor: "#FFFFFF"
                        RotationAnimator on rotation {
                            running: trackingBox.visible
                            from: 0
                            to: 360
                            duration: 1400
                            loops: Animation.Infinite
                        }
                    }
                    Text {
                        text: "抓取物料及定位"
                        color: "#FFFFFF"
                        font.pixelSize: 9
                        font.bold: true
                    }
                }
            }

            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 8
                spacing: 4

                Text {
                    width: parent.width
                    text: "STATE: ANALYZING..."
                    color: "#FFFFFF"
                    font.family: "monospace"
                    font.pixelSize: 9
                    font.bold: true
                }
                Text {
                    text: "CONFIDENCE: 94.6%"
                    color: "#B4C5FF"
                    font.family: "monospace"
                    font.pixelSize: 8
                }
                Rectangle {
                    width: parent.width
                    height: 3
                    color: "#402563EB"
                    Rectangle {
                        width: parent.width * 0.946
                        height: parent.height
                        color: "#3B82F6"
                    }
                }
            }
        }

        Rectangle {
            anchors.fill: parent
            color: "#99111C2D"
            visible: root.connected && root.detectionPaused

            Row {
                anchors.centerIn: parent
                spacing: 10
                LineIcon {
                    width: 22
                    height: 22
                    name: "pause"
                    iconColor: "#FFFFFF"
                }
                Text {
                    text: "检测通道已暂停"
                    color: "#FFFFFF"
                    font.pixelSize: 17
                    font.bold: true
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            onDoubleClicked: {
                if (!root.connected) {
                    root.addCameraRequested(root.slotIndex)
                }
            }
        }
    }

    Rectangle {
        id: productionPanel
        x: videoPanel.x + videoPanel.width + root.mainGap
        y: root.mainTop
        width: root.rightWidth
        height: root.productionHeight
        radius: 7
        color: "#FFFFFF"
        border.color: "#C3C6D7"

        Row {
            x: 12
            y: 12
            width: parent.width - 24
            height: 24
            spacing: 8

            LineIcon {
                width: 17
                height: 17
                anchors.verticalCenter: parent.verticalCenter
                name: "activity"
                iconColor: "#0053DB"
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "实时产量概览"
                color: "#111C2D"
                font.pixelSize: 14
                font.bold: true
            }

            Text {
                width: parent.width - x
                anchors.verticalCenter: parent.verticalCenter
                text: "UPDATE " + root.currentTimeText
                color: "#64748B"
                horizontalAlignment: Text.AlignRight
                font.family: "monospace"
                font.pixelSize: 8
            }
        }

        Rectangle {
            x: 10
            y: 42
            width: parent.width - 20
            height: 1
            color: "#C3C6D7"
        }

        Grid {
            id: productionGrid
            x: 10
            y: 50
            width: parent.width - 20
            height: 110
            columns: 2
            rows: 2
            columnSpacing: 7
            rowSpacing: 7

            Repeater {
                model: root.productionStats

                Rectangle {
                    width: (productionGrid.width - productionGrid.columnSpacing) / 2
                    height: (productionGrid.height - productionGrid.rowSpacing) / 2
                    radius: 4
                    color: modelData.bg
                    border.color: modelData.border

                    Column {
                        anchors.centerIn: parent
                        spacing: 4

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: modelData.label
                            color: modelData.color
                            font.pixelSize: 9
                            font.bold: true
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: modelData.value
                            color: modelData.color
                            font.family: "monospace"
                            font.pixelSize: 16
                            font.bold: true
                        }
                    }
                }
            }
        }

        Rectangle {
            x: 10
            y: parent.height - 32
            width: parent.width - 20
            height: 1
            color: "#D8DCE8"
        }

        Text {
            x: 12
            y: parent.height - 25
            text: "良率达成率"
            color: "#434655"
            font.pixelSize: 9
        }

        Text {
            anchors.right: parent.right
            anchors.rightMargin: 12
            y: parent.height - 25
            text: root.yieldRate.toFixed(1) + "%"
            color: "#059669"
            font.family: "monospace"
            font.pixelSize: 9
            font.bold: true
        }
    }

    Rectangle {
        id: workflowPanel
        x: productionPanel.x
        y: productionPanel.y + productionPanel.height + 14
        width: root.rightWidth
        height: root.mainHeight - productionPanel.height - 14
        radius: 7
        color: "#FFFFFF"
        border.color: "#C3C6D7"
        clip: true

        Row {
            id: tabs
            x: 10
            y: 8
            width: parent.width - 20
            height: 30
            spacing: 18

            Item {
                width: 106
                height: parent.height

                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 7
                    LineIcon {
                        width: 15
                        height: 15
                        name: "workflow"
                        iconColor: root.rightTab === "sop" ? "#0053DB" : "#94A3B8"
                    }
                    Text {
                        text: "当前作业流程"
                        color: root.rightTab === "sop" ? "#0053DB" : "#64748B"
                        font.pixelSize: 13
                        font.bold: root.rightTab === "sop"
                    }
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 2
                    color: root.rightTab === "sop" ? "#0053DB" : "transparent"
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.rightTab = "sop"
                }
            }

            Item {
                width: 82
                height: parent.height

                Row {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 7
                    LineIcon {
                        width: 15
                        height: 15
                        name: "terminal"
                        iconColor: root.rightTab === "logs" ? "#0053DB" : "#94A3B8"
                    }
                    Text {
                        text: "实时日志"
                        color: root.rightTab === "logs" ? "#0053DB" : "#64748B"
                        font.pixelSize: 13
                        font.bold: root.rightTab === "logs"
                    }
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 2
                    color: root.rightTab === "logs" ? "#0053DB" : "transparent"
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.rightTab = "logs"
                }
            }

            Text {
                width: parent.width - x
                anchors.verticalCenter: parent.verticalCenter
                text: root.rightTab === "sop" ? "步骤 4/6" :
                      ((root.logModel ? root.logModel.count : 0) + " 条记录")
                color: "#64748B"
                horizontalAlignment: Text.AlignRight
                font.family: "monospace"
                font.pixelSize: 9
            }
        }

        Rectangle {
            x: 10
            y: tabs.y + tabs.height + 4
            width: parent.width - 20
            height: 1
            color: "#C3C6D7"
        }

        ListView {
            id: sopList
            visible: root.rightTab === "sop"
            x: 10
            y: tabs.y + tabs.height + 14
            width: parent.width - 20
            height: parent.height - y - 10
            spacing: 7
            clip: true
            model: root.sopSteps

            delegate: Rectangle {
                width: sopList.width - 7
                height: Math.max(48, Math.min(56, (sopList.height - 28) / 5))
                radius: 4
                color: root.stateBackground(modelData.result)
                border.color: modelData.result === "WAIT" ? "#D8DCE8" : root.stateColor(modelData.result)
                opacity: modelData.result === "WAIT" ? 0.52 : 1

                LineIcon {
                    x: 9
                    anchors.verticalCenter: parent.verticalCenter
                    width: 15
                    height: 15
                    name: modelData.result === "PASS" ? "check"
                                                      : (modelData.result === "NG" ? "x"
                                                                                  : (modelData.result === "RUNNING" ? "play" : "circle"))
                    iconColor: root.stateColor(modelData.result)

                    RotationAnimator on rotation {
                        running: modelData.result === "RUNNING" && !root.detectionPaused
                        from: 0
                        to: 360
                        duration: 1900
                        loops: Animation.Infinite
                    }
                }

                Column {
                    x: 34
                    width: parent.width - 42
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 3

                    Text {
                        width: parent.width
                        text: "步骤 " + modelData.no + ": " + modelData.name
                        color: modelData.result === "WAIT" ? "#64748B" : root.stateColor(modelData.result)
                        font.pixelSize: 12
                        font.bold: modelData.result !== "WAIT"
                        elide: Text.ElideRight
                    }
                    Text {
                        width: parent.width
                        text: modelData.detail
                        color: root.stateColor(modelData.result)
                        visible: text.length > 0
                        font.family: "monospace"
                        font.pixelSize: 9
                        font.bold: true
                        elide: Text.ElideRight
                    }
                }

                SequentialAnimation on opacity {
                    running: modelData.result === "RUNNING" && !root.detectionPaused
                    loops: Animation.Infinite
                    NumberAnimation { to: 0.62; duration: 700 }
                    NumberAnimation { to: 1; duration: 700 }
                }
            }

            ScrollBar.vertical: ScrollBar {
                policy: sopList.contentHeight > sopList.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
            }
        }

        Item {
            visible: root.rightTab === "logs"
            x: 10
            y: tabs.y + tabs.height + 10
            width: parent.width - 20
            height: parent.height - y - 8

            Row {
                id: logActions
                anchors.right: parent.right
                height: 28
                spacing: 5

                Rectangle {
                    width: 30
                    height: 26
                    radius: 4
                    color: exportMouse.containsMouse ? "#E7EEFF" : "#F8FAFC"
                    border.color: "#C3C6D7"
                    LineIcon {
                        anchors.centerIn: parent
                        width: 14
                        height: 14
                        name: "download"
                        iconColor: "#0053DB"
                    }
                    MouseArea {
                        id: exportMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.exportLogs()
                    }
                }

                Rectangle {
                    width: 30
                    height: 26
                    radius: 4
                    color: clearMouse.containsMouse ? "#FFF1F2" : "#F8FAFC"
                    border.color: "#C3C6D7"
                    LineIcon {
                        anchors.centerIn: parent
                        width: 14
                        height: 14
                        name: "trash"
                        iconColor: "#DC2626"
                    }
                    MouseArea {
                        id: clearMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.clearLogs()
                    }
                }
            }

            ListView {
                y: 34
                width: parent.width
                height: parent.height - 34
                spacing: 7
                clip: true
                model: root.logModel

                delegate: Row {
                    width: ListView.view.width
                    height: 30
                    spacing: 7

                    Text {
                        width: 54
                        text: "[" + timeText + "]"
                        color: "#94A3B8"
                        font.family: "monospace"
                        font.pixelSize: 8
                        elide: Text.ElideRight
                    }
                    Rectangle {
                        width: 48
                        height: 18
                        radius: 3
                        color: "#F1F5F9"
                        border.color: root.logTypeColor(typeText)
                        Text {
                            anchors.centerIn: parent
                            text: typeText
                            color: root.logTypeColor(typeText)
                            font.pixelSize: 8
                            font.bold: true
                        }
                    }
                    Text {
                        width: parent.width - x
                        text: messageText
                        color: "#334155"
                        font.pixelSize: 9
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }

    Rectangle {
        id: snapshotBand
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: footer.top
        height: root.snapshotHeight
        color: "#FFFFFF"
        border.color: "#C3C6D7"

        Flickable {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            anchors.topMargin: 10
            anchors.bottomMargin: 8
            contentWidth: snapshotRow.width
            contentHeight: height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Row {
                id: snapshotRow
                height: parent.height
                spacing: 10

                Repeater {
                    model: root.checkpointModel

                    Rectangle {
                        id: snapshotCard
                        property string cardState: result === "RUNNING" && root.detectionPaused ? "WAIT" : result
                        property real cardConfidence: index === 0 ? 0.97
                                                       : (index === 1 ? 0.94
                                                                      : (index === 2 ? 0.42 : 0.0))
                        property url cardImageSource: snapshotReady && root.controller
                                                      ? root.controller.snapshotSource(root.slotIndex,
                                                                                       index,
                                                                                       snapshotRevision)
                                                      : ""

                        width: Math.max(144, Math.min(164, (root.width - 98) / 6))
                        height: parent.height
                        radius: 7
                        color: root.stateBackground(cardState)
                        border.color: cardState === "WAIT" ? "#D8DCE8" : root.stateColor(cardState)
                        opacity: cardState === "WAIT" ? 0.5 : 1
                        clip: true
                        scale: cardMouse.containsMouse && (cardState === "PASS" || cardState === "NG") ? 1.025 : 1

                        Behavior on scale { NumberAnimation { duration: 130 } }

                        InspectionThumbnail {
                            id: thumbnail
                            x: 5
                            y: 5
                            width: parent.width - 10
                            height: parent.height - 49
                            slotIndex: index
                            state: snapshotCard.cardState
                            imageSource: snapshotCard.cardImageSource
                            imageReady: snapshotReady
                        }

                        Rectangle {
                            anchors.right: thumbnail.right
                            anchors.top: thumbnail.top
                            anchors.margins: 5
                            width: 39
                            height: 14
                            radius: 2
                            color: "#B3000000"
                            Text {
                                anchors.centerIn: parent
                                text: "SLOT " + slotNo
                                color: "#FFFFFF"
                                font.family: "monospace"
                                font.pixelSize: 6
                                font.bold: true
                            }
                        }

                        Text {
                            x: 6
                            y: thumbnail.y + thumbnail.height + 5
                            width: parent.width - 12
                            text: name
                            color: "#111C2D"
                            font.pixelSize: 9
                            font.bold: true
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            x: 6
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 4
                            width: Math.min(parent.width - 34, statusText.implicitWidth + 18)
                            height: 18
                            radius: 9
                            color: cardState === "PASS" ? "#D1FAE5"
                                                       : (cardState === "NG" ? "#FFE4E6"
                                                                            : (cardState === "RUNNING" ? "#DBEAFE" : "#F1F5F9"))

                            Text {
                                id: statusText
                                anchors.centerIn: parent
                                text: root.stateLabel(snapshotCard.cardState)
                                color: root.stateColor(snapshotCard.cardState)
                                font.pixelSize: 8
                                font.bold: true
                            }
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.rightMargin: 5
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 7
                            text: snapshotCard.cardConfidence > 0
                                  ? Math.round(snapshotCard.cardConfidence * 100) + "%" : ""
                            color: "#334155"
                            font.family: "monospace"
                            font.pixelSize: 8
                            font.bold: true
                        }

                        MouseArea {
                            id: cardMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: snapshotCard.cardState === "PASS" ||
                                         snapshotCard.cardState === "NG"
                                         ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onDoubleClicked: root.openDiagnostic(index,
                                                                 slotNo,
                                                                 name,
                                                                 snapshotCard.cardState,
                                                                 snapshotCard.cardConfidence,
                                                                 snapshotReady,
                                                                 snapshotCard.cardImageSource)
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: footer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: root.footerHeight
        color: "#263143"

        Row {
            anchors.left: parent.left
            anchors.leftMargin: 18
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            Rectangle {
                width: 7
                height: 7
                radius: 4
                color: root.connected ? "#10B981" : "#64748B"
            }
            Text {
                text: "系统状态：" + (root.connected ? "运行正常" : "等待摄像头")
                color: "#D8E3FB"
                font.family: "monospace"
                font.pixelSize: 9
            }
        }

        Row {
            anchors.right: parent.right
            anchors.rightMargin: 18
            anchors.verticalCenter: parent.verticalCenter
            spacing: 16

            Repeater {
                model: [
                    { icon: "globe", text: "IP: 192.168.1.104" },
                    { icon: "settings", text: "协议: RTSP/554" },
                    { icon: "cpu", text: "核心计算: READY" },
                    { icon: "workflow", text: "消息总线: CONNECTED" },
                    { icon: "clock", text: "更新时间: " + root.currentTimeText }
                ]

                Row {
                    spacing: 5
                    LineIcon {
                        width: 12
                        height: 12
                        anchors.verticalCenter: parent.verticalCenter
                        name: modelData.icon
                        iconColor: "#B4C5FF"
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.text
                        color: "#D8E3FB"
                        font.family: "monospace"
                        font.pixelSize: 8
                        font.bold: true
                    }
                }
            }
        }
    }

    Rectangle {
        id: settingsPanel
        width: 310
        height: 184
        anchors.right: parent.right
        anchors.rightMargin: 14
        anchors.top: header.bottom
        anchors.topMargin: 6
        radius: 7
        color: "#FFFFFF"
        border.color: "#C3C6D7"
        visible: root.settingsOpen
        z: 120

        Column {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 9

            Row {
                width: parent.width
                height: 24

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "通道与 MQTT 工具"
                    color: "#111C2D"
                    font.pixelSize: 12
                    font.bold: true
                }
                Text {
                    width: parent.width - x
                    anchors.verticalCenter: parent.verticalCenter
                    text: "test/from-rk"
                    color: "#64748B"
                    horizontalAlignment: Text.AlignRight
                    font.family: "monospace"
                    font.pixelSize: 8
                }
            }

            Rectangle {
                width: parent.width
                height: 64
                radius: 5
                color: "#F8FAFC"
                border.color: mqttTestInput.activeFocus ? "#2563EB" : "#C3C6D7"

                TextEdit {
                    id: mqttTestInput
                    anchors.fill: parent
                    anchors.margins: 9
                    anchors.rightMargin: 44
                    color: "#111C2D"
                    font.pixelSize: 11
                    wrapMode: TextEdit.Wrap
                    selectByMouse: true
                }

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 9
                    anchors.top: parent.top
                    anchors.topMargin: 9
                    text: "输入 MQTT 测试消息"
                    color: "#94A3B8"
                    font.pixelSize: 10
                    visible: mqttTestInput.text.length === 0 && !mqttTestInput.activeFocus
                }

                Rectangle {
                    width: 32
                    height: 32
                    radius: 4
                    anchors.right: parent.right
                    anchors.rightMargin: 7
                    anchors.verticalCenter: parent.verticalCenter
                    color: sendMouse.containsMouse ? "#125DD0" : "#0053DB"
                    LineIcon {
                        anchors.centerIn: parent
                        width: 15
                        height: 15
                        name: "send"
                        iconColor: "#FFFFFF"
                    }
                    MouseArea {
                        id: sendMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.submitMqttTest()
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: 38
                radius: 5
                color: releaseMouse.containsMouse ? "#FFF1F2" : "#FFFFFF"
                border.color: "#FCA5A5"

                Row {
                    anchors.centerIn: parent
                    spacing: 8
                    LineIcon {
                        width: 15
                        height: 15
                        name: "close"
                        iconColor: "#DC2626"
                    }
                    Text {
                        text: "释放当前摄像头通道"
                        color: "#DC2626"
                        font.pixelSize: 11
                        font.bold: true
                    }
                }

                MouseArea {
                    id: releaseMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.settingsOpen = false
                        root.releaseRequested(root.slotIndex)
                    }
                }
            }

            Text {
                width: parent.width
                text: "Broker 192.168.1.9:1883  |  RX test/from-nx"
                color: "#64748B"
                horizontalAlignment: Text.AlignHCenter
                font.family: "monospace"
                font.pixelSize: 8
            }
        }
    }

    DiagnosticDialog {
        id: diagnosticDialog
        onCloseRequested: visible = false
    }
}
