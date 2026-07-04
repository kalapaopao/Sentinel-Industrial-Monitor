import QtQuick 2.15
import "../components"

Item {
    id: root

    property real designWidth: 1920
    property real designHeight: 1080
    property real uiScaleFactor: 0.94
    property real viewScale: Math.min(root.width / root.designWidth, root.height / root.designHeight) * root.uiScaleFactor
    property int slotIndex: 0
    property string title: "通道 01"
    property string status: "online"
    property string detail: ""
    property int revision: 0
    property bool connected: false
    property var logModel
    property var controller

    signal backRequested()
    signal releaseRequested(int slotIndex)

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

    Rectangle {
        anchors.fill: parent
        color: "#F9F9F9"
    }

    Item {
        id: canvas
        width: root.designWidth
        height: root.designHeight
        x: (root.width - width * root.viewScale) / 2
        y: 0
        scale: root.viewScale
        transformOrigin: Item.TopLeft

        Rectangle {
            anchors.fill: parent
            color: "#F9F9F9"
        }

        Rectangle {
            id: header
            width: 1920
            height: 80
            color: "#FFFFFF"
            border.color: "#10D9C3AD"

            AppButton {
                x: 40
                y: 18
                width: 116
                height: 44
                text: "返回概览"
                normalColor: "#FFFFFF"
                hoverColor: "#F7F4F1"
                textColor: "#544433"
                borderColor: "#00FFFFFF"
                onClicked: root.backRequested()
            }

            Rectangle {
                x: 188
                y: 24
                width: 1
                height: 32
                color: "#4DD9C3AD"
            }

            Text {
                x: 221
                y: 14
                width: 300
                height: 26
                text: root.title
                color: "#1B1B1B"
                font.pixelSize: 20
                font.weight: Font.Black
                elide: Text.ElideRight
            }

            Rectangle {
                x: 405
                y: 16
                width: statusLabel.implicitWidth + 28
                height: 22
                radius: 11
                color: root.status === "online" ? "#DCFCE7" : (root.status === "error" ? "#FDE2DD" : "#F5E9DF")

                Text {
                    id: statusLabel
                    anchors.centerIn: parent
                    text: root.statusText()
                    color: root.status === "online" ? "#15803D" : (root.status === "error" ? "#BA1A1A" : "#954A00")
                    font.pixelSize: 11
                    font.weight: Font.Bold
                }
            }

            Text {
                x: 221
                y: 44
                width: 360
                height: 18
                text: "Sentinel Industrial Monitor System"
                color: "#80544433"
                font.pixelSize: 10
                font.weight: Font.Bold
                elide: Text.ElideRight
            }

            AppButton {
                x: 1688
                y: 18
                width: 132
                height: 44
                text: "释放通道"
                normalColor: "#FFF4F1"
                hoverColor: "#FFE8E1"
                textColor: "#C64E3A"
                borderColor: "#F1D4CB"
                onClicked: root.releaseRequested(root.slotIndex)
            }

            Text {
                x: 1848
                y: 27
                width: 24
                height: 24
                text: "⚙"
                color: "#544433"
                font.pixelSize: 24
            }
        }

        Rectangle {
            id: videoPanel
            x: 4
            y: 94
            width: 1231
            height: 728
            radius: 32
            color: "#111111"
            clip: true

            Image {
                anchors.fill: parent
                source: "qrc:/stitch_demo/qt_quick3/assets/flex_1_bg_black_squircle_relative_overflow_hidde.png"
                fillMode: Image.Stretch
                visible: !root.connected
            }

            Image {
                anchors.fill: parent
                source: root.connected && root.controller ? root.controller.frameSource(root.slotIndex, root.revision) : ""
                cache: false
                asynchronous: true
                fillMode: Image.PreserveAspectCrop
                visible: root.connected
            }

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.leftMargin: 28
                anchors.topMargin: 24
                width: 228
                height: 74
                radius: 16
                color: "#CC15171B"

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 18
                    anchors.top: parent.top
                    anchors.topMargin: 13
                    text: "CAM_" + ("0" + (root.slotIndex + 1)).slice(-2)
                    color: "#FFFFFF"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                }

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 18
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 13
                    width: parent.width - 36
                    text: root.connected ? root.detail : "当前通道没有可用画面"
                    color: "#C9CAD0"
                    font.pixelSize: 12
                    elide: Text.ElideRight
                }
            }
        }

        Rectangle {
            x: 1244
            y: 95
            width: 648
            height: 311
            radius: 24
            color: "#FFFFFF"
            border.color: "#26D9C3AD"
        }

        Rectangle {
            x: 1244
            y: 414
            width: 648
            height: 404
            radius: 24
            color: "#FFFFFF"
            border.color: "#26D9C3AD"
        }

        Rectangle {
            x: 1244
            y: 826
            width: 648
            height: 244
            radius: 24
            color: "#FFFFFF"
            border.color: "#26D9C3AD"
        }

        Text {
            x: 1280
            y: 128
            text: "通道状态"
            color: "#1B1B1B"
            font.pixelSize: 22
            font.weight: Font.Black
        }

        Column {
            x: 1280
            y: 180
            width: 560
            spacing: 12

            Repeater {
                model: [
                    { label: "解码策略", value: "D3D11VA / DXVA2 / SW fallback" },
                    { label: "传输模式", value: "RTSP over TCP" },
                    { label: "码流", value: "主码流 stream=0" },
                    { label: "显示策略", value: "PreserveAspectCrop / 自动适配" }
                ]

                Rectangle {
                    width: 560
                    height: 42
                    radius: 16
                    color: "#F7F7F7"

                    Text {
                        x: 18
                        y: 5
                        text: modelData.label
                        color: "#9A928D"
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                    }

                    Text {
                        x: 18
                        y: 22
                        width: 520
                        text: modelData.value
                        color: "#38332F"
                        font.pixelSize: 15
                        font.weight: Font.Medium
                        elide: Text.ElideRight
                    }
                }
            }
        }

        Text {
            x: 1280
            y: 448
            text: "识别流程"
            color: "#1B1B1B"
            font.pixelSize: 20
            font.weight: Font.Black
        }

        Column {
            x: 1280
            y: 500
            spacing: 14

            Repeater {
                model: [
                    { no: "01", step: "TL3576 初次识别", state: "PASS", cost: "1.2s" },
                    { no: "02", step: "TCP 触发 Nano", state: "READY", cost: "-" },
                    { no: "03", step: "Nano 二次识别", state: "WAIT", cost: "-" },
                    { no: "04", step: "结果返回 TL3576", state: "WAIT", cost: "-" }
                ]

                Rectangle {
                    width: 560
                    height: 44
                    radius: 12
                    color: modelData.state === "PASS" ? "#F0FDF4" : (modelData.state === "READY" ? "#FFF7ED" : "#F8F8F8")

                    Text {
                        x: 16
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.no
                        color: "#8B837E"
                        font.pixelSize: 13
                        font.family: "Consolas"
                    }

                    Text {
                        x: 72
                        anchors.verticalCenter: parent.verticalCenter
                        width: 260
                        text: modelData.step
                        color: "#38332F"
                        font.pixelSize: 14
                        font.weight: Font.Medium
                        elide: Text.ElideRight
                    }

                    Text {
                        x: 380
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.state
                        color: modelData.state === "PASS" ? "#16A34A" : (modelData.state === "READY" ? "#F59E0B" : "#A8A1A0")
                        font.pixelSize: 12
                        font.weight: Font.Bold
                    }

                    Text {
                        x: 500
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.cost
                        color: "#6F6761"
                        font.pixelSize: 13
                        font.family: "Consolas"
                    }
                }
            }
        }

        Text {
            x: 1280
            y: 858
            text: "设备连接详情"
            color: "#1B1B1B"
            font.pixelSize: 20
            font.weight: Font.Black
        }

        Column {
            x: 1280
            y: 910
            width: 560
            spacing: 16

            Repeater {
                model: [
                    { label: "IP 地址", value: "192.168.1.10" },
                    { label: "端口 / 协议", value: "554 / RTSP" },
                    { label: "同步状态", value: "REAL-TIME SYNC" }
                ]

                Row {
                    width: 560
                    height: 24

                    Text {
                        width: 160
                        text: modelData.label
                        color: "#8B837E"
                        font.pixelSize: 13
                    }

                    Text {
                        width: 400
                        text: modelData.value
                        color: "#38332F"
                        horizontalAlignment: Text.AlignRight
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }
                }
            }
        }

        Rectangle {
            id: logPanel
            x: 16
            y: 824
            width: 1206
            height: 240
            color: "transparent"

            Text {
                x: 0
                y: 3
                text: "通道运行日志"
                color: "#99544433"
                font.pixelSize: 12
                font.weight: Font.Bold
            }

            Rectangle {
                x: -2
                y: 35
                width: 1211
                height: 208
                radius: 22
                color: "#FFFFFF"
                border.color: "#26D9C3AD"
            }

            ListView {
                x: 26
                y: 58
                width: 1120
                height: 156
                clip: true
                spacing: 8
                model: root.logModel

                delegate: Row {
                    width: ListView.view.width
                    height: 22
                    spacing: 22

                    Text {
                        width: 116
                        text: "[" + timeText + "]"
                        color: "#A8A1A0"
                        font.family: "Consolas"
                        font.pixelSize: 13
                    }

                    Text {
                        width: 112
                        text: typeText
                        color: typeText === "ERROR" ? "#D9534F" : "#A65F18"
                        font.family: "Consolas"
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }

                    Text {
                        width: 820
                        text: messageText
                        color: "#69625F"
                        font.family: "Consolas"
                        font.pixelSize: 13
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
