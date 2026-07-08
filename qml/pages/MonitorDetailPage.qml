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
    property bool showBackButton: true
    property bool showDetectionOverlays: false
    property string bottomPanelMode: "log"
    property string currentTimeText: ""
    property bool detectionPaused: false
    property bool emergencyStopped: false

    property string stationName: "组装线 A"
    property string operatorName: "张三"
    property string workMode: "常规顺序"
    property string stationState: "运行"
    property real yieldRate: 98.28
    property var productionStats: [
        { label: "累计检测", value: "1,284", color: "#F3F4F6", bg: "#0B0F14" },
        { label: "合格数量", value: "1,262", color: "#22C55E", bg: "#102019" },
        { label: "不合格数量", value: "22", color: "#EF4444", bg: "#261417" },
        { label: "平均 CT", value: "8.4s", color: "#FF8A2A", bg: "#241B13" }
    ]
    property var sopSteps: [
        { no: "01", name: "放置工件", result: "PASS", cost: "0.8s" },
        { no: "02", name: "锁紧螺丝 x4", result: "PASS", cost: "15.6s" },
        { no: "03", name: "外观完整性检查", result: "RUNNING", cost: "3.1s" },
        { no: "04", name: "标定贴附", result: "WAIT", cost: "-" },
        { no: "05", name: "结果上传", result: "WAIT", cost: "-" }
    ]
    property var deviceInfo: [
        { label: "IP 地址", value: "192.168.1.10" },
        { label: "端口 / 协议", value: "554 / RTSP" },
        { label: "解码引擎", value: "D3D11VA / H.265" },
        { label: "Nano 同步", value: "READY" }
    ]

    readonly property color colorIndustrialBg: "#101418"
    readonly property color colorCardBg: "#1B2027"
    readonly property color colorCardAlt: "#242A33"
    readonly property color colorTerminalBg: "#0B0F14"
    readonly property color colorBorder: "#2D3238"
    readonly property color colorBorderSoft: "#343A42"
    readonly property color colorBrandOrange: "#FF8A2A"
    readonly property color colorPassGreen: "#22C55E"
    readonly property color colorNgRed: "#EF4444"
    readonly property color colorWaitGray: "#6B7280"
    readonly property color colorTextMain: "#F3F4F6"
    readonly property color colorTextMuted: "#9CA3AF"
    readonly property string monoFont: "Consolas"

    property real pageMargin: Math.max(16, Math.min(24, width * 0.018))
    property real headerHeight: Math.max(72, Math.min(84, height * 0.09))
    property real gap: Math.max(12, Math.min(18, width * 0.012))
    property real rightWidth: Math.max(318, Math.min(380, width * 0.27))
    property real contentTop: pageMargin + headerHeight + gap
    property real contentBottom: height - pageMargin
    property real contentHeight: Math.max(0, contentBottom - contentTop)
    property real logHeight: Math.max(168, Math.min(228, contentHeight * 0.29))
    property real leftWidth: Math.max(620, width - pageMargin * 2 - gap - rightWidth)
    property real videoHeight: Math.max(300, contentHeight - logHeight - gap)
    property real rightAvailableHeight: contentHeight
    property real productionPanelHeight: Math.max(188, Math.min(220, rightAvailableHeight * 0.31))
    property real sopPanelHeight: Math.max(230, Math.min(310, rightAvailableHeight * 0.43))
    property real devicePanelHeight: Math.max(132, rightAvailableHeight - productionPanelHeight - sopPanelHeight - gap * 2)
    property real sopNoColumnRatio: 0.12
    property real sopStepColumnRatio: 0.48
    property real sopResultColumnRatio: 0.24
    property real sopCostColumnRatio: 0.16
    property real sopScrollBarWidth: 14

    signal backRequested()
    signal releaseRequested(int slotIndex)
    signal addCameraRequested(int slotIndex)
    signal mqttTestRequested(string message)

    onStatusChanged: {
        if (root.status === "empty" || root.status === "connecting" || root.status === "error") {
            root.detectionPaused = false
        }
    }

    function updateCurrentTimeText() {
        var now = new Date()
        root.currentTimeText = ("0" + now.getHours()).slice(-2) + ":" +
                               ("0" + now.getMinutes()).slice(-2) + ":" +
                               ("0" + now.getSeconds()).slice(-2)
    }

    function visualState() {
        if (root.emergencyStopped || root.status === "error") {
            return "error"
        }
        if (root.status === "connecting") {
            return "running"
        }
        if (root.connected || root.status === "online") {
            return root.detectionPaused ? "ready" : "running"
        }
        return root.status === "ready" ? "ready" : "empty"
    }

    function statusText() {
        var state = root.visualState()
        if (state === "running") {
            return "running / 监测中"
        }
        if (state === "ready") {
            return "ready / 待机中"
        }
        if (state === "error") {
            return root.emergencyStopped ? "error / 急停" : "error / 异常"
        }
        return "empty / 未就绪"
    }

    function stateColor() {
        var state = root.visualState()
        if (state === "running") {
            return root.colorBrandOrange
        }
        if (state === "ready") {
            return root.colorPassGreen
        }
        if (state === "error") {
            return root.colorNgRed
        }
        return root.colorWaitGray
    }

    function stateBackground() {
        var state = root.visualState()
        if (state === "running") {
            return "#332217"
        }
        if (state === "ready") {
            return "#13251A"
        }
        if (state === "error") {
            return "#2A1518"
        }
        return "#20252C"
    }

    function resultColor(result) {
        if (result === "PASS") {
            return root.colorPassGreen
        }
        if (result === "NG" || result === "ERROR") {
            return root.colorNgRed
        }
        if (result === "RUNNING") {
            return root.colorBrandOrange
        }
        return root.colorWaitGray
    }

    function resultBackground(result) {
        if (result === "PASS") {
            return "#13251A"
        }
        if (result === "NG" || result === "ERROR") {
            return "#2A1518"
        }
        if (result === "RUNNING") {
            return "#332217"
        }
        return "#20252C"
    }

    function logTypeColor(type) {
        if (type === "ERROR") {
            return root.colorNgRed
        }
        if (type === "AI") {
            return root.colorBrandOrange
        }
        if (type === "CAMERA") {
            return "#60A5FA"
        }
        if (type === "MQTT") {
            return "#A78BFA"
        }
        return root.colorPassGreen
    }

    function exportTimestampText() {
        var now = new Date()
        return now.getFullYear() + "-" +
               ("0" + (now.getMonth() + 1)).slice(-2) + "-" +
               ("0" + now.getDate()).slice(-2) + " " +
               ("0" + now.getHours()).slice(-2) + ":" +
               ("0" + now.getMinutes()).slice(-2) + ":" +
               ("0" + now.getSeconds()).slice(-2)
    }

    function exportDeviceInfoLine() {
        var parts = []
        for (var i = 0; i < root.deviceInfo.length; ++i) {
            parts.push(root.deviceInfo[i].label + "=" + root.deviceInfo[i].value)
        }
        return "设备信息：" + parts.join("; ")
    }

    function exportLogContent() {
        var lines = [
            root.exportDeviceInfoLine(),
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

    function addUiLog(typeText, messageText) {
        if (!root.logModel) {
            return
        }
        root.logModel.insert(0, {
            "timeText": root.currentTimeText.length > 0 ? root.currentTimeText : "00:00:00",
            "typeText": typeText,
            "messageText": messageText
        })
        while (root.logModel.count > 120) {
            root.logModel.remove(root.logModel.count - 1)
        }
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

    function toggleDetection() {
        if (!root.connected && root.status !== "online") {
            return
        }
        root.detectionPaused = !root.detectionPaused
        root.addUiLog("SYSTEM", root.detectionPaused ? "用户人工暂停检测流。" : "检测流已恢复，继续执行 SOP。")
    }

    function toggleEmergency() {
        root.emergencyStopped = !root.emergencyStopped
        root.addUiLog(root.emergencyStopped ? "ERROR" : "SYSTEM",
                      root.emergencyStopped ? "急停触发：通道进入安全锁定状态。" : "急停恢复：通道等待人工确认。")
    }

    function submitMqttTest() {
        var message = mqttTestInput.text.trim()
        if (message.length === 0) {
            return
        }
        root.mqttTestRequested(message)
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
        color: root.colorIndustrialBg
    }

    Rectangle {
        id: header
        x: root.pageMargin
        y: root.pageMargin
        width: parent.width - root.pageMargin * 2
        height: root.headerHeight
        radius: 14
        color: root.colorCardBg
        border.color: root.colorBorder
        clip: true

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 2
            color: root.colorBrandOrange
        }

        AppButton {
            id: backButton
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            visible: root.showBackButton
            width: root.showBackButton ? 96 : 0
            height: 36
            text: "返回概览"
            fontPixelSize: 12
            fontFamily: root.monoFont
            normalColor: "#20252C"
            hoverColor: "#242A33"
            pressedColor: "#151A20"
            textColor: root.colorTextMuted
            borderColor: root.colorBorderSoft
            onClicked: root.backRequested()
        }

        Column {
            anchors.left: root.showBackButton ? backButton.right : parent.left
            anchors.leftMargin: root.showBackButton ? 16 : 18
            anchors.right: topActions.left
            anchors.rightMargin: 18
            anchors.verticalCenter: parent.verticalCenter
            spacing: 7

            Row {
                width: parent.width
                spacing: 10

                Text {
                    text: root.title
                    color: root.colorTextMain
                    font.family: root.monoFont
                    font.pixelSize: Math.max(18, Math.min(22, root.headerHeight * 0.28))
                    font.weight: Font.Black
                    width: Math.min(330, parent.width)
                    elide: Text.ElideRight
                }

                Rectangle {
                    height: 24
                    width: statusValue.implicitWidth + 32
                    radius: 12
                    color: root.stateBackground()
                    border.color: root.stateColor()
                    border.width: 1

                    Row {
                        anchors.centerIn: parent
                        spacing: 7

                        Rectangle {
                            width: 7
                            height: 7
                            radius: 4
                            color: root.stateColor()
                        }

                        Text {
                            id: statusValue
                            text: root.statusText()
                            color: root.stateColor()
                            font.family: root.monoFont
                            font.pixelSize: 11
                            font.weight: Font.Bold
                        }
                    }
                }

                Rectangle {
                    height: 24
                    width: yieldValueHeader.implicitWidth + 30
                    radius: 12
                    color: root.yieldRate >= 98 ? "#13251A" : "#332217"
                    border.color: root.yieldRate >= 98 ? root.colorPassGreen : root.colorBrandOrange
                    border.width: 1

                    Text {
                        id: yieldValueHeader
                        anchors.centerIn: parent
                        text: "良率 " + root.yieldRate.toFixed(2) + "%"
                        color: root.yieldRate >= 98 ? root.colorPassGreen : root.colorBrandOrange
                        font.family: root.monoFont
                        font.pixelSize: 11
                        font.weight: Font.Bold
                    }
                }
            }

            Text {
                width: parent.width
                text: "工位 " + root.stationName + " / 作业员 " + root.operatorName + " / 模式 " + root.workMode
                color: root.colorTextMuted
                font.pixelSize: 11
                font.weight: Font.Medium
                elide: Text.ElideRight
            }
        }

        Row {
            id: topActions
            anchors.right: parent.right
            anchors.rightMargin: 18
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10

            AppButton {
                width: 126
                height: 38
                radius: 8
                text: root.connected ? "切换摄像头" : "添加摄像头"
                fontFamily: root.monoFont
                fontPixelSize: 12
                primary: true
                normalColor: "#20252C"
                hoverColor: "#242A33"
                pressedColor: "#151A20"
                textColor: root.colorTextMain
                borderColor: root.colorBrandOrange
                enabled: !root.emergencyStopped
                onClicked: root.addCameraRequested(root.slotIndex)
            }

            AppButton {
                width: 126
                height: 38
                radius: 8
                text: root.detectionPaused ? "开始检测" : "暂停检测"
                fontFamily: root.monoFont
                fontPixelSize: 12
                primary: true
                normalColor: root.detectionPaused ? "#13251A" : "#332217"
                hoverColor: root.detectionPaused ? "#183220" : "#3D2819"
                pressedColor: "#151A20"
                textColor: root.detectionPaused ? root.colorPassGreen : root.colorBrandOrange
                borderColor: root.detectionPaused ? root.colorPassGreen : root.colorBrandOrange
                enabled: (root.connected || root.status === "online") && !root.emergencyStopped
                onClicked: root.toggleDetection()
            }

            Rectangle {
                id: releaseStopGroup
                width: 188
                height: 38
                radius: 8
                color: root.colorCardAlt
                border.color: root.colorBorderSoft
                clip: true

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 100
                    color: releaseMouse.pressed ? "#151A20" : (releaseMouse.containsMouse ? "#29303A" : "#00000000")

                    Text {
                        anchors.centerIn: parent
                        text: "释放通道"
                        color: (root.connected || root.status !== "empty") && !root.emergencyStopped ? root.colorTextMuted : root.colorWaitGray
                        font.family: root.monoFont
                        font.pixelSize: 11
                        font.weight: Font.Bold
                    }

                    MouseArea {
                        id: releaseMouse
                        anchors.fill: parent
                        enabled: (root.connected || root.status !== "empty") && !root.emergencyStopped
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.detectionPaused = false
                            root.releaseRequested(root.slotIndex)
                        }
                    }
                }

                Rectangle {
                    x: 100
                    y: 7
                    width: 1
                    height: parent.height - 14
                    color: root.colorBorderSoft
                }

                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 87
                    color: root.emergencyStopped ? root.colorPassGreen : root.colorNgRed

                    Text {
                        anchors.centerIn: parent
                        text: root.emergencyStopped ? "恢复" : "急停"
                        color: root.emergencyStopped ? "#06130A" : "#FFFFFF"
                        font.family: root.monoFont
                        font.pixelSize: 12
                        font.weight: Font.Black
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.toggleEmergency()
                    }
                }
            }
        }
    }

    Rectangle {
        id: videoPanel
        x: root.pageMargin
        y: root.contentTop
        width: root.leftWidth
        height: root.videoHeight
        radius: 16
        color: root.colorCardBg
        border.color: root.colorBorder
        clip: true

        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: 15
            color: root.connected ? "#05070A" : "#24282D"
        }

        Image {
            anchors.fill: parent
            anchors.margins: 1
            source: root.connected && root.controller ? root.controller.frameSource(root.slotIndex, root.revision) : ""
            cache: false
            asynchronous: false
            fillMode: Image.PreserveAspectCrop
            visible: root.connected
        }

        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.leftMargin: 16
            anchors.topMargin: 16
            width: Math.max(176, Math.min(260, parent.width * 0.28))
            height: 62
            radius: 10
            color: "#CC0B0F14"
            border.color: "#2F363F"
            clip: true

            Text {
                anchors.left: parent.left
                anchors.leftMargin: 14
                anchors.top: parent.top
                anchors.topMargin: 10
                text: "CAM_" + ("0" + (root.slotIndex + 1)).slice(-2)
                color: root.colorTextMain
                font.family: root.monoFont
                font.pixelSize: 13
                font.weight: Font.Bold
            }

            Text {
                anchors.left: parent.left
                anchors.leftMargin: 14
                anchors.right: parent.right
                anchors.rightMargin: 14
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 10
                text: root.connected ? "实时画面 / SOP 检测中" : "等待摄像头画面"
                color: root.colorTextMuted
                font.pixelSize: 11
                elide: Text.ElideRight
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            height: 2
            y: Math.max(74, parent.height * 0.52)
            visible: root.connected && !root.detectionPaused && !root.emergencyStopped
            color: root.colorBrandOrange
            opacity: 0.65
        }

        Column {
            anchors.centerIn: parent
            width: parent.width - 80
            spacing: 12
            visible: !root.connected

            Text {
                width: parent.width
                text: "当前工位没有可用画面"
                color: root.colorTextMuted
                font.pixelSize: Math.max(15, Math.min(20, root.videoHeight * 0.04))
                font.weight: Font.Bold
                horizontalAlignment: Text.AlignHCenter
            }

            AppButton {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 118
                height: 34
                radius: 8
                text: "添加摄像头"
                fontFamily: root.monoFont
                fontPixelSize: 11
                normalColor: "#20252C"
                hoverColor: "#242A33"
                pressedColor: "#151A20"
                textColor: root.colorBrandOrange
                borderColor: "#4B3628"
                enabled: !root.emergencyStopped
                onClicked: root.addCameraRequested(root.slotIndex)
            }

            Text {
                width: parent.width
                text: "也可以双击画面区域配置 RTSP 通道"
                color: root.colorWaitGray
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
            }
        }

        MouseArea {
            anchors.fill: parent
            enabled: !root.connected && !root.emergencyStopped
            cursorShape: Qt.PointingHandCursor
            onDoubleClicked: root.addCameraRequested(root.slotIndex)
        }
    }

    Rectangle {
        id: logPanel
        x: root.pageMargin
        y: videoPanel.y + videoPanel.height + root.gap
        width: root.leftWidth
        height: root.logHeight
        radius: 14
        color: root.colorCardBg
        border.color: root.colorBorder
        clip: true

        Rectangle {
            id: bottomHeader
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 42
            color: "#151A20"

            Row {
                anchors.left: parent.left
                anchors.leftMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                spacing: 24

                Repeater {
                    model: [
                        { key: "log", label: "作业检测日志" },
                        { key: "snapshots", label: "检测快照" },
                        { key: "mqtt", label: "MQTT测试" }
                    ]

                    Item {
                        width: tabLabel.implicitWidth
                        height: bottomHeader.height

                        Text {
                            id: tabLabel
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.label
                            color: root.bottomPanelMode === modelData.key ? root.colorBrandOrange : root.colorTextMuted
                            font.family: root.monoFont
                            font.pixelSize: 12
                            font.weight: root.bottomPanelMode === modelData.key ? Font.Bold : Font.Medium
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 2
                            color: root.bottomPanelMode === modelData.key ? root.colorBrandOrange : "#00000000"
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.bottomPanelMode = modelData.key
                        }
                    }
                }
            }

            Row {
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.verticalCenter: parent.verticalCenter
                visible: root.bottomPanelMode === "log"
                spacing: 16

                Text {
                    text: "导出日志"
                    color: root.colorTextMuted
                    font.pixelSize: 11
                    font.weight: Font.Bold

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.exportLogs()
                    }
                }

                Text {
                    text: "清空"
                    color: root.colorNgRed
                    font.pixelSize: 11
                    font.weight: Font.Bold

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.clearLogs()
                    }
                }
            }
        }

        Rectangle {
            id: logSurface
            visible: root.bottomPanelMode === "log"
            x: 12
            y: bottomHeader.height + 10
            width: parent.width - 24
            height: parent.height - y - 12
            radius: 10
            color: root.colorTerminalBg
            border.color: "#202631"
            clip: true

            ListView {
                anchors.fill: parent
                anchors.margins: 12
                clip: true
                spacing: 5
                model: root.logModel

                delegate: Row {
                    width: ListView.view.width
                    height: 18
                    spacing: 14

                    Text {
                        width: 82
                        text: "[" + timeText + "]"
                        color: root.colorWaitGray
                        font.family: root.monoFont
                        font.pixelSize: 11
                    }

                    Text {
                        width: 74
                        text: typeText
                        color: root.logTypeColor(typeText)
                        font.family: root.monoFont
                        font.pixelSize: 11
                        font.weight: Font.Bold
                    }

                    Text {
                        width: Math.max(80, parent.width - 184)
                        text: messageText
                        color: root.colorTextMain
                        font.family: root.monoFont
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }
                }
            }
        }

        Flickable {
            id: checkpointFlickable
            visible: root.bottomPanelMode === "snapshots"
            x: 14
            y: bottomHeader.height + 12
            width: parent.width - 28
            height: parent.height - y - 14
            contentWidth: checkpointRow.width
            contentHeight: height
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            Row {
                id: checkpointRow
                height: parent.height
                spacing: 12

                Repeater {
                    model: root.checkpointModel

                    Rectangle {
                        width: Math.max(176, Math.min(210, checkpointFlickable.width * 0.22))
                        height: checkpointFlickable.height
                        radius: 12
                        color: root.colorCardAlt
                        border.color: snapshotReady ? root.colorBrandOrange : root.colorBorderSoft
                        clip: true

                        Rectangle {
                            id: snapshotFrame
                            x: 8
                            y: 8
                            width: parent.width - 16
                            height: Math.max(64, parent.height - 50)
                            radius: 9
                            color: snapshotReady ? "#05070A" : root.colorTerminalBg
                            clip: true

                            Image {
                                anchors.fill: parent
                                source: snapshotReady && root.controller
                                    ? root.controller.snapshotSource(root.slotIndex, index, snapshotRevision)
                                    : ""
                                cache: false
                                asynchronous: false
                                fillMode: Image.PreserveAspectCrop
                                visible: snapshotReady
                            }

                            Text {
                                anchors.centerIn: parent
                                width: parent.width - 16
                                text: snapshotReady ? "" : "待检测"
                                color: root.colorWaitGray
                                font.pixelSize: 12
                                font.weight: Font.Bold
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                            }
                        }

                        Text {
                            x: 8
                            y: snapshotFrame.y + snapshotFrame.height + 8
                            width: parent.width - 16
                            text: "Slot " + slotNo + "：" + name
                            color: snapshotReady ? root.colorTextMain : root.colorTextMuted
                            font.pixelSize: 11
                            font.weight: Font.Bold
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }
                    }
                }
            }

            ScrollBar.horizontal: ScrollBar {
                policy: checkpointFlickable.contentWidth > checkpointFlickable.width ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
            }
        }

        Rectangle {
            id: mqttPanel
            visible: root.bottomPanelMode === "mqtt"
            x: 14
            y: bottomHeader.height + 12
            width: parent.width - 28
            height: parent.height - y - 14
            radius: 10
            color: root.colorTerminalBg
            border.color: mqttTestInput.activeFocus ? root.colorBrandOrange : "#202631"
            border.width: mqttTestInput.activeFocus ? 2 : 1
            clip: true

            TextEdit {
                id: mqttTestInput
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                anchors.topMargin: 12
                anchors.bottomMargin: 48
                color: root.colorTextMain
                font.family: root.monoFont
                font.pixelSize: 12
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                clip: true
            }

            Text {
                anchors.left: mqttTestInput.left
                anchors.top: mqttTestInput.top
                text: "输入 MQTT 测试消息"
                color: root.colorWaitGray
                font.pixelSize: 12
                visible: mqttTestInput.text.length === 0 && !mqttTestInput.activeFocus
            }

            AppButton {
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.rightMargin: 10
                anchors.bottomMargin: 8
                width: 74
                height: 32
                radius: 8
                text: "发送"
                fontFamily: root.monoFont
                fontPixelSize: 11
                normalColor: "#332217"
                hoverColor: "#3D2819"
                pressedColor: "#151A20"
                textColor: root.colorBrandOrange
                borderColor: "#4B3628"
                onClicked: root.submitMqttTest()
            }
        }
    }

    Rectangle {
        id: productionPanel
        x: root.pageMargin + root.leftWidth + root.gap
        y: root.contentTop
        width: root.rightWidth
        height: root.productionPanelHeight
        radius: 14
        color: root.colorCardBg
        border.color: root.colorBorder
        clip: true

        Row {
            id: productionHeader
            x: 16
            y: 15
            width: parent.width - 32
            height: 22

            Text {
                width: parent.width * 0.58
                text: "实时产量概览"
                color: root.colorTextMain
                font.pixelSize: 14
                font.weight: Font.Black
                elide: Text.ElideRight
            }

            Text {
                width: parent.width * 0.42
                text: "更新 " + root.currentTimeText
                color: root.colorWaitGray
                font.family: root.monoFont
                font.pixelSize: 10
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideRight
            }
        }

        Grid {
            id: statGrid
            x: 16
            y: productionHeader.y + productionHeader.height + 14
            width: parent.width - 32
            height: Math.max(92, parent.height - y - 42)
            columns: 2
            rows: 2
            columnSpacing: 10
            rowSpacing: 10

            Repeater {
                model: root.productionStats

                Rectangle {
                    width: (statGrid.width - statGrid.columnSpacing) / 2
                    height: (statGrid.height - statGrid.rowSpacing) / 2
                    radius: 10
                    color: modelData.bg
                    border.color: modelData.color
                    border.width: index === 0 ? 0 : 1
                    opacity: 0.95

                    Column {
                        anchors.centerIn: parent
                        width: parent.width - 16
                        spacing: 4

                        Text {
                            width: parent.width
                            text: modelData.label
                            color: root.colorTextMuted
                            font.pixelSize: 10
                            font.weight: Font.Bold
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }

                        Text {
                            width: parent.width
                            text: modelData.value
                            color: modelData.color
                            font.family: root.monoFont
                            font.pixelSize: Math.max(18, Math.min(24, parent.parent.height * 0.38))
                            font.weight: Font.Black
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }

        Text {
            id: yieldLabel
            x: 16
            y: parent.height - 32
            width: parent.width - 32
            text: "良率达成率"
            color: root.colorTextMuted
            font.pixelSize: 10
            font.weight: Font.Bold
        }

        Text {
            anchors.right: yieldTrack.right
            y: yieldLabel.y
            text: root.yieldRate.toFixed(2) + "%"
            color: root.yieldRate >= 98 ? root.colorPassGreen : root.colorBrandOrange
            font.family: root.monoFont
            font.pixelSize: 10
            font.weight: Font.Bold
        }

        Rectangle {
            id: yieldTrack
            x: 16
            y: parent.height - 13
            width: parent.width - 32
            height: 6
            radius: 3
            color: root.colorTerminalBg

            Rectangle {
                width: parent.width * Math.max(0, Math.min(1, root.yieldRate / 100))
                height: parent.height
                radius: parent.radius
                color: root.yieldRate >= 98 ? root.colorPassGreen : root.colorBrandOrange
            }
        }
    }

    Rectangle {
        id: sopPanel
        x: productionPanel.x
        y: productionPanel.y + productionPanel.height + root.gap
        width: root.rightWidth
        height: root.sopPanelHeight
        radius: 14
        color: root.colorCardBg
        border.color: root.colorBorder
        clip: true

        Text {
            id: sopTitle
            x: 16
            y: 15
            width: parent.width - 32
            text: "当前作业检测流（SOP）"
            color: root.colorTextMain
            font.pixelSize: 14
            font.weight: Font.Black
            elide: Text.ElideRight
        }

        Row {
            id: sopTableHeader
            x: 16
            y: sopTitle.y + sopTitle.height + 15
            width: parent.width - 32 - root.sopScrollBarWidth
            height: 20

            Text {
                width: parent.width * root.sopNoColumnRatio
                text: "NO."
                color: root.colorWaitGray
                font.family: root.monoFont
                font.pixelSize: 10
                font.weight: Font.Bold
            }

            Text {
                width: parent.width * root.sopStepColumnRatio
                text: "检测步骤"
                color: root.colorWaitGray
                font.pixelSize: 10
                font.weight: Font.Bold
            }

            Text {
                width: parent.width * root.sopResultColumnRatio
                text: "结果"
                color: root.colorWaitGray
                font.pixelSize: 10
                font.weight: Font.Bold
                horizontalAlignment: Text.AlignHCenter
            }

            Text {
                width: parent.width * root.sopCostColumnRatio
                text: "用时"
                color: root.colorWaitGray
                font.pixelSize: 10
                font.weight: Font.Bold
                horizontalAlignment: Text.AlignRight
            }
        }

        ListView {
            id: sopRows
            x: 16
            y: sopTableHeader.y + sopTableHeader.height + 6
            width: parent.width - 32
            height: Math.max(80, parent.height - y - 16)
            spacing: 8
            clip: true
            model: root.sopSteps
            rightMargin: root.sopScrollBarWidth

            delegate: Rectangle {
                width: sopRows.width - sopRows.rightMargin
                height: 36
                radius: 8
                color: root.resultBackground(modelData.result)
                border.color: modelData.result === "RUNNING" ? root.colorBrandOrange : "#00000000"
                border.width: modelData.result === "RUNNING" ? 1 : 0

                Text {
                    x: 10
                    width: parent.width * root.sopNoColumnRatio - x
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.no
                    color: root.resultColor(modelData.result)
                    font.family: root.monoFont
                    font.pixelSize: 10
                    font.weight: Font.Bold
                }

                Text {
                    x: parent.width * root.sopNoColumnRatio
                    width: parent.width * root.sopStepColumnRatio
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.name
                    color: modelData.result === "RUNNING" ? root.colorBrandOrange : root.colorTextMain
                    font.pixelSize: 11
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                }

                Text {
                    x: parent.width * (root.sopNoColumnRatio + root.sopStepColumnRatio)
                    width: parent.width * root.sopResultColumnRatio
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.result
                    color: root.resultColor(modelData.result)
                    font.family: root.monoFont
                    font.pixelSize: 10
                    font.weight: Font.Bold
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                }

                Text {
                    x: parent.width * (root.sopNoColumnRatio + root.sopStepColumnRatio + root.sopResultColumnRatio)
                    width: parent.width * root.sopCostColumnRatio - 8
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.cost
                    color: root.colorTextMuted
                    font.family: root.monoFont
                    font.pixelSize: 10
                    horizontalAlignment: Text.AlignRight
                    elide: Text.ElideRight
                }
            }

            ScrollBar.vertical: ScrollBar {
                width: root.sopScrollBarWidth
                policy: sopRows.contentHeight > sopRows.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
            }
        }
    }

    Rectangle {
        id: devicePanel
        x: productionPanel.x
        y: sopPanel.y + sopPanel.height + root.gap
        width: root.rightWidth
        height: root.devicePanelHeight
        radius: 14
        color: root.colorCardBg
        border.color: root.colorBorder
        clip: true

        Text {
            id: deviceTitle
            x: 16
            y: 15
            text: "设备连接详情"
            color: root.colorTextMain
            font.pixelSize: 14
            font.weight: Font.Black
        }

        Column {
            id: deviceRows
            x: 16
            y: deviceTitle.y + deviceTitle.height + 15
            width: parent.width - 32
            height: Math.max(40, parent.height - y - 14)
            spacing: Math.max(7, Math.min(11, height * 0.08))

            Repeater {
                model: root.deviceInfo

                Row {
                    width: deviceRows.width
                    height: Math.max(18, Math.min(22, (deviceRows.height - deviceRows.spacing * (root.deviceInfo.length - 1)) / root.deviceInfo.length))

                    Text {
                        width: parent.width * 0.42
                        text: modelData.label
                        color: root.colorTextMuted
                        font.pixelSize: 11
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width * 0.58
                        text: modelData.value
                        color: modelData.value === "READY" ? root.colorPassGreen : root.colorTextMain
                        horizontalAlignment: Text.AlignRight
                        font.family: root.monoFont
                        font.pixelSize: 11
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
