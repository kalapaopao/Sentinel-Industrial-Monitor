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

    property string stationName: "组装线 A"
    property string operatorName: "张三"
    property string workMode: "常规顺序"
    property string stationState: "运行"
    property real yieldRate: 98.28
    property var productionStats: [
        { label: "累计检测", value: "1,284", color: "#1F2933", bg: "#F6F6F7" },
        { label: "合格数量", value: "1,262", color: "#16A34A", bg: "#ECFDF3" },
        { label: "不合格数量", value: "22", color: "#D92D20", bg: "#FEF3F2" },
        { label: "平均 CT", value: "8.4s", color: "#F59E0B", bg: "#FFF7E6" }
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

    property real pageMargin: Math.max(18, Math.min(34, width * 0.018))
    property real headerHeight: Math.max(66, Math.min(78, height * 0.085))
    property real gap: Math.max(10, Math.min(18, width * 0.012))
    property real rightWidth: Math.max(560, Math.min(680, width * 0.36))
    property real videoAspectRatio: 16 / 10
    property real contentTop: headerHeight + gap
    property real contentBottom: height - pageMargin
    property real contentHeight: Math.max(0, contentBottom - contentTop)
    property real logHeight: Math.max(150, Math.min(230, contentHeight * 0.3))
    property real maxLeftWidth: Math.max(520, width - pageMargin * 2 - gap - rightWidth)
    property real maxVideoHeight: Math.max(240, contentHeight - logHeight - gap)
    property real leftWidth: Math.max(520, Math.min(maxLeftWidth, maxVideoHeight * videoAspectRatio))
    property real videoHeight: Math.max(240, Math.min(maxVideoHeight, leftWidth / videoAspectRatio))
    property real layoutWidth: leftWidth + gap + rightWidth
    property real layoutX: Math.max(pageMargin, (width - layoutWidth) / 2)
    property real rightAvailableHeight: Math.max(0, contentHeight - gap * 2)
    property real productionPanelHeight: Math.max(188, Math.min(250, rightAvailableHeight * 0.32))
    property real sopPanelHeight: Math.max(240, Math.min(330, rightAvailableHeight * 0.44))
    property real devicePanelHeight: Math.max(118, rightAvailableHeight - productionPanelHeight - sopPanelHeight)
    property real sopNoColumnRatio: 0.12
    property real sopStepColumnRatio: 0.48
    property real sopResultColumnRatio: 0.22
    property real sopCostColumnRatio: 0.18
    property real sopScrollBarWidth: 18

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

    function statusText() {
        if (root.status === "online") {
            return "在线"
        }
        if (root.status === "connecting") {
            return "连接中"
        }
        if (root.status === "error") {
            return "异常"
        }
        return root.status
    }

    function resultColor(result) {
        if (result === "PASS") {
            return "#16A34A"
        }
        if (result === "NG") {
            return "#D92D20"
        }
        if (result === "RUNNING") {
            return "#F59E0B"
        }
        return "#A8A1A0"
    }

    function resultBackground(result) {
        if (result === "PASS") {
            return "#F0FDF4"
        }
        if (result === "NG") {
            return "#FEF3F2"
        }
        if (result === "RUNNING") {
            return "#FFF7ED"
        }
        return "#F8F8F8"
    }

    function logTypeColor(type) {
        if (type === "ERROR") {
            return "#D9534F"
        }
        if (type === "AI") {
            return "#A65F18"
        }
        if (type === "CAMERA") {
            return "#2563EB"
        }
        return "#6F6761"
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
        color: "#F9F9F9"
    }

    Rectangle {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: root.headerHeight
        color: "#FFFFFF"
        border.color: "#10D9C3AD"

        AppButton {
            id: backButton
            anchors.left: parent.left
            anchors.leftMargin: root.pageMargin
            anchors.verticalCenter: parent.verticalCenter
            visible: root.showBackButton
            width: root.showBackButton ? Math.max(92, Math.min(112, root.width * 0.07)) : 0
            height: Math.max(36, Math.min(42, root.headerHeight * 0.56))
            text: "返回概览"
            normalColor: "#FFFFFF"
            hoverColor: "#F7F4F1"
            textColor: "#544433"
            borderColor: "#00FFFFFF"
            onClicked: root.backRequested()
        }

        Column {
            anchors.left: root.showBackButton ? backButton.right : parent.left
            anchors.leftMargin: root.showBackButton ? Math.max(22, root.gap) : root.pageMargin
            anchors.right: headerKpis.left
            anchors.rightMargin: Math.max(16, root.gap)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 3

            Row {
                width: parent.width
                spacing: 10

                Text {
                    text: root.title
                    color: "#1B1B1B"
                    font.pixelSize: Math.max(18, Math.min(21, root.headerHeight * 0.29))
                    font.weight: Font.Black
                    width: Math.min(360, parent.width)
                    elide: Text.ElideRight
                }
            }

            Row {
                width: parent.width
                spacing: 12

                Text {
                    width: Math.min(360, parent.width)
                    text: "工位 " + root.stationName + " / 作业员 " + root.operatorName + " / 模式 " + root.workMode
                    color: "#80544433"
                    font.pixelSize: 10
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }
            }
        }

        Row {
            id: headerKpis
            anchors.right: releaseButton.left
            anchors.rightMargin: Math.max(16, root.gap)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10

            Rectangle {
                width: statusLabel.implicitWidth + statusValue.implicitWidth + 26
                height: 28
                radius: 14
                color: root.status === "online" ? "#DCFCE7" : (root.status === "error" ? "#FDE2DD" : "#F5E9DF")

                Row {
                    anchors.centerIn: parent
                    spacing: 6

                    Text {
                        id: statusLabel
                        text: "状态"
                        color: "#9A928D"
                        font.pixelSize: 10
                        font.weight: Font.Medium
                    }

                    Text {
                        id: statusValue
                        text: root.statusText()
                        color: root.status === "online" ? "#15803D" : (root.status === "error" ? "#BA1A1A" : "#954A00")
                        font.pixelSize: 11
                        font.weight: Font.Bold
                    }
                }
            }

            Rectangle {
                width: yieldLabelHeader.implicitWidth + yieldValueHeader.implicitWidth + 26
                height: 28
                radius: 14
                color: "#FFF7E6"

                Row {
                    anchors.centerIn: parent
                    spacing: 6

                    Text {
                        id: yieldLabelHeader
                        text: "良率"
                        color: "#9A928D"
                        font.pixelSize: 10
                        font.weight: Font.Medium
                    }

                    Text {
                        id: yieldValueHeader
                        text: root.yieldRate.toFixed(2) + "%"
                        color: "#F59E0B"
                        font.pixelSize: 12
                        font.weight: Font.Bold
                    }
                }
            }
        }

        AppButton {
            id: releaseButton
            anchors.right: parent.right
            anchors.rightMargin: root.pageMargin
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(104, Math.min(120, root.width * 0.075))
            height: Math.max(36, Math.min(42, root.headerHeight * 0.56))
            text: "释放通道"
            normalColor: "#FFF4F1"
            hoverColor: "#FFE8E1"
            textColor: "#C64E3A"
            borderColor: "#F1D4CB"
            onClicked: root.releaseRequested(root.slotIndex)
        }
    }

    Rectangle {
        id: videoPanel
        x: root.layoutX
        y: root.contentTop
        width: root.leftWidth
        height: root.videoHeight
        radius: Math.max(18, Math.min(26, width * 0.018))
        color: "#111111"
        clip: true

        Image {
            anchors.fill: parent
            source: root.connected && root.controller ? root.controller.frameSource(root.slotIndex, root.revision) : ""
            cache: false
            asynchronous: false
            fillMode: Image.PreserveAspectCrop
            visible: root.connected
        }

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: root.connected ? "#00000000" : "#1A1A1A"
        }

        Text {
            anchors.centerIn: parent
            text: root.connected ? "" : "当前工位没有可用画面"
            color: "#BFC2CA"
            font.pixelSize: Math.max(15, Math.min(20, root.videoHeight * 0.04))
            font.weight: Font.Medium
            visible: !root.connected
        }

        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.leftMargin: Math.max(16, parent.width * 0.015)
            anchors.topMargin: Math.max(14, parent.height * 0.025)
            width: Math.max(176, Math.min(252, parent.width * 0.24))
            height: Math.max(58, Math.min(72, parent.height * 0.16))
            radius: 14
            color: "#CC15171B"
            clip: true

            Text {
                anchors.left: parent.left
                anchors.leftMargin: 16
                anchors.top: parent.top
                anchors.topMargin: Math.max(8, parent.height * 0.15)
                text: "CAM_" + ("0" + (root.slotIndex + 1)).slice(-2)
                color: "#FFFFFF"
                font.pixelSize: Math.max(12, Math.min(14, parent.height * 0.24))
                font.weight: Font.Bold
            }

            Text {
                anchors.left: parent.left
                anchors.leftMargin: 16
                anchors.right: parent.right
                anchors.rightMargin: 16
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Math.max(8, parent.height * 0.15)
                text: root.connected ? "实时检测 / SOP 流程识别中" : "等待摄像头画面"
                color: "#C9CAD0"
                font.pixelSize: Math.max(10, Math.min(12, parent.height * 0.2))
                elide: Text.ElideRight
            }
        }

        MouseArea {
            anchors.fill: parent
            enabled: !root.connected
            cursorShape: Qt.PointingHandCursor
            onDoubleClicked: root.addCameraRequested(root.slotIndex)
        }
    }

    Rectangle {
        id: logPanel
        x: root.layoutX
        y: videoPanel.y + videoPanel.height + root.gap
        width: root.leftWidth
        height: Math.max(0, root.contentBottom - y)
        radius: 22
        color: "#FFFFFF"
        border.color: "#EEE8E3"
        clip: true

        Item {
            id: bottomHeader
            x: Math.max(16, parent.width * 0.014)
            y: Math.max(10, parent.height * 0.08)
            width: parent.width - x * 2
            height: 28

            Row {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: 22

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
                            color: root.bottomPanelMode === modelData.key ? "#1B1B1B" : "#8B837E"
                            font.pixelSize: 12
                            font.weight: root.bottomPanelMode === modelData.key ? Font.Bold : Font.Medium
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 2
                            radius: 1
                            color: root.bottomPanelMode === modelData.key ? "#A65F18" : "#00000000"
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
                anchors.verticalCenter: parent.verticalCenter
                visible: root.bottomPanelMode === "log"
                spacing: 12

                Item {
                    width: exportLogLabel.implicitWidth
                    height: bottomHeader.height

                    Text {
                        id: exportLogLabel
                        anchors.centerIn: parent
                        text: "导出记录"
                        color: "#A65F18"
                        font.pixelSize: 10
                        font.weight: Font.Bold
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.exportLogs()
                    }
                }

                Item {
                    width: clearLogLabel.implicitWidth
                    height: bottomHeader.height

                    Text {
                        id: clearLogLabel
                        anchors.centerIn: parent
                        text: "清空"
                        color: "#A65F18"
                        font.pixelSize: 10
                        font.weight: Font.Bold
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.clearLogs()
                    }
                }
            }
        }

        ListView {
            visible: root.bottomPanelMode === "log"
            x: bottomHeader.x
            y: bottomHeader.y + bottomHeader.height + Math.max(8, parent.height * 0.06)
            width: parent.width - x * 2
            height: Math.max(40, parent.height - y - 10)
            clip: true
            spacing: Math.max(3, Math.min(5, parent.height * 0.03))
            model: root.logModel

            delegate: Row {
                width: ListView.view.width
                height: Math.max(17, Math.min(19, logPanel.height * 0.11))
                spacing: Math.max(12, Math.min(20, logPanel.width * 0.014))

                Text {
                    width: Math.max(76, Math.min(94, parent.width * 0.14))
                    text: "[" + timeText + "]"
                    color: "#A8A1A0"
                    font.family: "Consolas"
                    font.pixelSize: Math.max(10, Math.min(11, parent.height * 0.62))
                }

                Text {
                    width: Math.max(70, Math.min(88, parent.width * 0.13))
                    text: typeText
                    color: root.logTypeColor(typeText)
                    font.family: "Consolas"
                    font.pixelSize: Math.max(10, Math.min(11, parent.height * 0.62))
                    font.weight: Font.Bold
                }

                Text {
                    width: Math.max(80, parent.width - x - 12)
                    text: messageText
                    color: "#69625F"
                    font.family: "Consolas"
                    font.pixelSize: Math.max(10, Math.min(11, parent.height * 0.62))
                    elide: Text.ElideRight
                }
            }
        }

        Flickable {
            id: checkpointFlickable
            visible: root.bottomPanelMode === "snapshots"
            x: bottomHeader.x
            y: bottomHeader.y + bottomHeader.height + Math.max(8, parent.height * 0.06)
            width: parent.width - x * 2
            height: Math.max(40, parent.height - y - 16)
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
                        width: Math.max(178, Math.min(210, checkpointFlickable.width * 0.22))
                        height: checkpointFlickable.height
                        radius: 12
                        color: snapshotReady ? "#FFFFFF" : "#F3F4F6"
                        border.color: snapshotReady ? "#E7D8C8" : "#D1D5DB"
                        clip: true

                        Rectangle {
                            id: snapshotFrame
                            x: 8
                            y: 8
                            width: parent.width - 16
                            height: Math.max(58, parent.height - 48)
                            radius: 10
                            color: snapshotReady ? "#111111" : "#E5E7EB"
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
                                color: "#8B949E"
                                font.pixelSize: 13
                                font.weight: Font.Bold
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                            }
                        }

                        Text {
                            x: 8
                            y: snapshotFrame.y + snapshotFrame.height + 7
                            width: parent.width - 16
                            text: "Slot " + slotNo + "：" + name
                            color: snapshotReady ? "#38332F" : "#8B949E"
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
            x: bottomHeader.x
            y: bottomHeader.y + bottomHeader.height + Math.max(8, parent.height * 0.06)
            width: parent.width - x * 2
            height: Math.max(90, parent.height - y - 16)
            radius: 10
            color: "#FFFFFF"
            border.color: mqttTestInput.activeFocus ? "#B56A1F" : "#F1D4CB"
            border.width: mqttTestInput.activeFocus ? 2 : 1
            clip: true

            TextEdit {
                id: mqttTestInput
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                anchors.topMargin: 12
                anchors.bottomMargin: 50
                color: "#2B2B2F"
                font.pixelSize: 13
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                clip: true
            }

            Text {
                anchors.left: mqttTestInput.left
                anchors.top: mqttTestInput.top
                text: "输入 MQTT 测试消息"
                color: "#B8B0AA"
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
                radius: 9
                text: "发送"
                normalColor: "#FFF4F1"
                hoverColor: "#FFE8E1"
                pressedColor: "#F9D9CF"
                textColor: "#C64E3A"
                borderColor: "#F1D4CB"
                onClicked: root.submitMqttTest()
            }
        }
    }

    Rectangle {
        id: productionPanel
        x: root.layoutX + root.leftWidth + root.gap
        y: root.contentTop
        width: root.rightWidth
        height: root.productionPanelHeight
        radius: 24
        color: "#FFFFFF"
        border.color: "#EEE8E3"
        clip: true

        Row {
            id: productionHeader
            x: Math.max(18, parent.width * 0.065)
            y: Math.max(14, parent.height * 0.07)
            width: parent.width - x * 2
            height: 24

            Text {
                width: parent.width * 0.64
                text: "实时产量概览"
                color: "#1B1B1B"
                font.pixelSize: Math.max(16, Math.min(18, productionPanel.height * 0.09))
                font.weight: Font.Black
                elide: Text.ElideRight
            }

            Text {
                width: parent.width * 0.36
                text: "更新 " + root.currentTimeText
                color: "#C3B9B2"
                font.pixelSize: 10
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideRight
            }
        }

        Grid {
            id: statGrid
            x: productionHeader.x
            y: productionHeader.y + productionHeader.height + Math.max(10, productionPanel.height * 0.045)
            width: parent.width - x * 2
            height: Math.max(90, productionPanel.height - y - 42)
            columns: 2
            rows: 2
            columnSpacing: Math.max(8, width * 0.04)
            rowSpacing: Math.max(8, productionPanel.height * 0.04)

            Repeater {
                model: root.productionStats

                Rectangle {
                    width: (statGrid.width - statGrid.columnSpacing) / 2
                    height: (statGrid.height - statGrid.rowSpacing) / 2
                    radius: 14
                    color: modelData.bg

                    Column {
                        anchors.centerIn: parent
                        width: parent.width - 16
                        spacing: 4

                        Text {
                            width: parent.width
                            text: modelData.label
                            color: "#B08D82"
                            font.pixelSize: Math.max(10, Math.min(11, parent.parent.height * 0.18))
                            font.weight: Font.Bold
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }

                        Text {
                            width: parent.width
                            text: modelData.value
                            color: modelData.color
                            font.pixelSize: Math.max(22, Math.min(30, parent.parent.height * 0.42))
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
            x: productionHeader.x
            y: parent.height - 34
            width: 90
            text: "良率达成率"
            color: "#1F2933"
            font.pixelSize: 11
            font.weight: Font.Bold
        }

        Text {
            anchors.right: yieldTrack.right
            y: yieldLabel.y
            text: root.yieldRate.toFixed(2) + "%"
            color: "#F59E0B"
            font.pixelSize: 11
            font.weight: Font.Bold
        }

        Rectangle {
            id: yieldTrack
            x: productionHeader.x
            y: parent.height - 15
            width: parent.width - x * 2
            height: 7
            radius: 4
            color: "#F2EEE9"

            Rectangle {
                width: parent.width * Math.max(0, Math.min(1, root.yieldRate / 100))
                height: parent.height
                radius: parent.radius
                color: "#F59E0B"
            }
        }
    }

    Rectangle {
        id: sopPanel
        x: productionPanel.x
        y: productionPanel.y + productionPanel.height + root.gap
        width: root.rightWidth
        height: root.sopPanelHeight
        radius: 24
        color: "#FFFFFF"
        border.color: "#EEE8E3"
        clip: true

        Row {
            id: sopHeader
            x: Math.max(18, parent.width * 0.065)
            y: Math.max(14, parent.height * 0.06)
            width: parent.width - x * 2
            height: 26

            Text {
                width: parent.width
                text: "当前作业检测流（SOP）"
                color: "#1B1B1B"
                font.pixelSize: Math.max(16, Math.min(18, sopPanel.height * 0.065))
                font.weight: Font.Black
                elide: Text.ElideRight
            }
        }

        Row {
            id: sopTableHeader
            x: sopHeader.x
            y: sopHeader.y + sopHeader.height + Math.max(10, sopPanel.height * 0.035)
            width: parent.width - x * 2 - root.sopScrollBarWidth
            height: 22

            Text {
                width: parent.width * root.sopNoColumnRatio
                text: "NO."
                color: "#A8A1A0"
                font.pixelSize: 10
                font.weight: Font.Bold
            }

            Text {
                width: parent.width * root.sopStepColumnRatio
                text: "检测步骤"
                color: "#A8A1A0"
                font.pixelSize: 10
                font.weight: Font.Bold
            }

            Text {
                width: parent.width * root.sopResultColumnRatio
                text: "结果"
                color: "#A8A1A0"
                font.pixelSize: 10
                font.weight: Font.Bold
                horizontalAlignment: Text.AlignHCenter
            }

            Text {
                width: parent.width * root.sopCostColumnRatio
                text: "用时"
                color: "#A8A1A0"
                font.pixelSize: 10
                font.weight: Font.Bold
                horizontalAlignment: Text.AlignRight
            }
        }

        ListView {
            id: sopRows
            x: sopHeader.x
            y: sopTableHeader.y + sopTableHeader.height + 4
            width: parent.width - x * 2
            height: Math.max(80, parent.height - y - 16)
            spacing: Math.max(5, Math.min(10, height * 0.025))
            clip: true
            model: root.sopSteps
            rightMargin: root.sopScrollBarWidth

            delegate: Rectangle {
                width: sopRows.width - sopRows.rightMargin
                height: Math.max(30, Math.min(42, sopRows.height * 0.18))
                radius: Math.max(9, Math.min(12, height * 0.32))
                color: root.resultBackground(modelData.result)

                Text {
                    x: 12
                    width: parent.width * root.sopNoColumnRatio - x
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.no
                    color: modelData.result === "RUNNING" ? "#F59E0B" : "#8B837E"
                    font.pixelSize: Math.max(10, Math.min(11, parent.height * 0.3))
                    font.family: "Consolas"
                    font.weight: modelData.result === "RUNNING" ? Font.Bold : Font.Normal
                }

                Text {
                    x: parent.width * root.sopNoColumnRatio
                    width: parent.width * root.sopStepColumnRatio
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.name
                    color: modelData.result === "RUNNING" ? "#F59E0B" : "#38332F"
                    font.pixelSize: Math.max(11, Math.min(13, parent.height * 0.34))
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                }

                Text {
                    x: parent.width * (root.sopNoColumnRatio + root.sopStepColumnRatio)
                    width: parent.width * root.sopResultColumnRatio
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.result
                    color: root.resultColor(modelData.result)
                    font.pixelSize: Math.max(10, Math.min(11, parent.height * 0.3))
                    font.weight: Font.Bold
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                }

                Text {
                    x: parent.width * (root.sopNoColumnRatio + root.sopStepColumnRatio + root.sopResultColumnRatio)
                    width: parent.width * root.sopCostColumnRatio - 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.cost
                    color: "#6F6761"
                    font.pixelSize: Math.max(10, Math.min(11, parent.height * 0.3))
                    font.family: "Consolas"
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
        radius: 24
        color: "#FFFFFF"
        border.color: "#EEE8E3"
        clip: true

        Text {
            id: deviceTitle
            x: Math.max(18, parent.width * 0.065)
            y: Math.max(14, parent.height * 0.1)
            text: "设备连接详情"
            color: "#1B1B1B"
            font.pixelSize: Math.max(16, Math.min(19, parent.height * 0.13))
            font.weight: Font.Black
        }

        Column {
            id: deviceRows
            x: deviceTitle.x
            y: deviceTitle.y + deviceTitle.height + Math.max(12, parent.height * 0.08)
            width: parent.width - x * 2
            height: Math.max(40, parent.height - y - 12)
            spacing: Math.max(6, Math.min(12, height * 0.08))

            Repeater {
                model: root.deviceInfo

                Row {
                    width: deviceRows.width
                    height: Math.max(18, Math.min(22, (deviceRows.height - deviceRows.spacing * (root.deviceInfo.length - 1)) / root.deviceInfo.length))

                    Text {
                        width: parent.width * 0.44
                        text: modelData.label
                        color: "#8B837E"
                        font.pixelSize: Math.max(10, Math.min(12, parent.height * 0.58))
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width * 0.56
                        text: modelData.value
                        color: "#38332F"
                        horizontalAlignment: Text.AlignRight
                        font.pixelSize: Math.max(10, Math.min(12, parent.height * 0.58))
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
