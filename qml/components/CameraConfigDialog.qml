import QtQuick 2.15
import "."

Item {
    id: root

    property int slotIndex: -1
    property bool mainStream: true
    property bool tcpTransport: true

    signal accepted(int slotIndex, var config)
    signal cancelled()

    visible: false
    anchors.fill: parent

    function openForSlot(index) {
        var config = cameraController.defaultConfig()
        root.slotIndex = index
        titleInput.text = "CAM " + ("0" + (index + 1)).slice(-2)
        ipInput.text = config.ip
        portInput.text = config.rtspPort
        userInput.text = config.username
        passwordInput.text = config.password
        channelInput.text = config.channel
        customUrlInput.text = config.customUrl
        root.mainStream = true
        root.tcpTransport = true
        root.visible = true
        ipInput.forceActiveFocus()
    }

    function numberOr(text, fallbackValue) {
        var value = parseInt(text)
        return isNaN(value) ? fallbackValue : value
    }

    Rectangle {
        anchors.fill: parent
        color: "#66000000"

        MouseArea {
            anchors.fill: parent
            onClicked: {
                root.visible = false
                root.cancelled()
            }
        }
    }

    Rectangle {
        id: panel
        width: Math.min(680, parent.width - 48)
        height: 636
        radius: 28
        color: "#FFFFFF"
        anchors.centerIn: parent
        border.color: "#ECEEF2"
        border.width: 1

        MouseArea {
            anchors.fill: parent
        }

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 32
            anchors.top: parent.top
            anchors.topMargin: 28
            text: "添加网络摄像头"
            color: "#1D1D20"
            font.pixelSize: 24
            font.weight: Font.DemiBold
        }

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 32
            anchors.top: parent.top
            anchors.topMargin: 62
            text: "配置完成后，画面会 resize 后接入当前 slot。"
            color: "#858890"
            font.pixelSize: 14
        }

        Grid {
            id: inputGrid
            anchors.left: parent.left
            anchors.leftMargin: 32
            anchors.right: parent.right
            anchors.rightMargin: 32
            anchors.top: parent.top
            anchors.topMargin: 110
            columns: 2
            columnSpacing: 24
            rowSpacing: 18

            LabeledInput {
                id: titleInput
                label: "摄像头名称"
                placeholder: "CAM 01"
                width: (inputGrid.width - inputGrid.columnSpacing) / 2
            }

            LabeledInput {
                id: ipInput
                label: "IP 地址"
                placeholder: "192.168.1.10"
                width: (inputGrid.width - inputGrid.columnSpacing) / 2
            }

            LabeledInput {
                id: portInput
                label: "RTSP 端口"
                placeholder: "554"
                width: (inputGrid.width - inputGrid.columnSpacing) / 2
            }

            LabeledInput {
                id: channelInput
                label: "通道号"
                placeholder: "1"
                width: (inputGrid.width - inputGrid.columnSpacing) / 2
            }

            LabeledInput {
                id: userInput
                label: "用户名"
                placeholder: "admin"
                width: (inputGrid.width - inputGrid.columnSpacing) / 2
            }

            LabeledInput {
                id: passwordInput
                label: "密码"
                placeholder: "无密码可留空"
                password: true
                width: (inputGrid.width - inputGrid.columnSpacing) / 2
            }
        }

        Column {
            anchors.left: parent.left
            anchors.leftMargin: 32
            anchors.right: parent.right
            anchors.rightMargin: 32
            anchors.top: inputGrid.bottom
            anchors.topMargin: 20
            spacing: 18

            Row {
                spacing: 16

                Text {
                    width: 84
                    height: 38
                    verticalAlignment: Text.AlignVCenter
                    text: "码流"
                    color: "#6E7178"
                    font.pixelSize: 14
                    font.weight: Font.Medium
                }

                Rectangle {
                    width: 220
                    height: 38
                    radius: 14
                    color: "#F4F5F7"

                    Rectangle {
                        x: root.mainStream ? 4 : 110
                        y: 4
                        width: 106
                        height: 30
                        radius: 11
                        color: "#B56A1F"
                        Behavior on x { NumberAnimation { duration: 120 } }
                    }

                    Text {
                        x: 0
                        width: 110
                        height: parent.height
                        text: "主码流"
                        color: root.mainStream ? "#FFFFFF" : "#777B83"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }

                    Text {
                        x: 110
                        width: 110
                        height: parent.height
                        text: "子码流"
                        color: root.mainStream ? "#777B83" : "#FFFFFF"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: function(mouse) {
                            root.mainStream = mouse.x < width / 2
                        }
                    }
                }

                Text {
                    width: 70
                    height: 38
                    verticalAlignment: Text.AlignVCenter
                    text: "传输"
                    color: "#6E7178"
                    font.pixelSize: 14
                    font.weight: Font.Medium
                }

                Rectangle {
                    width: 180
                    height: 38
                    radius: 14
                    color: "#F4F5F7"

                    Rectangle {
                        x: root.tcpTransport ? 4 : 90
                        y: 4
                        width: 86
                        height: 30
                        radius: 11
                        color: "#B56A1F"
                        Behavior on x { NumberAnimation { duration: 120 } }
                    }

                    Text {
                        x: 0
                        width: 90
                        height: parent.height
                        text: "TCP"
                        color: root.tcpTransport ? "#FFFFFF" : "#777B83"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }

                    Text {
                        x: 90
                        width: 90
                        height: parent.height
                        text: "UDP"
                        color: root.tcpTransport ? "#777B83" : "#FFFFFF"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: function(mouse) {
                            root.tcpTransport = mouse.x < width / 2
                        }
                    }
                }
            }

            LabeledInput {
                id: customUrlInput
                label: "自定义 RTSP URL"
                placeholder: "留空则按 TL3576 参数规则自动生成"
                width: parent.width
            }
        }

        Row {
            anchors.right: parent.right
            anchors.rightMargin: 32
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 28
            spacing: 12

            AppButton {
                text: "取消"
                normalColor: "#F7F8FA"
                hoverColor: "#EEF0F4"
                textColor: "#545861"
                onClicked: {
                    root.visible = false
                    root.cancelled()
                }
            }

            AppButton {
                text: "接入摄像头"
                primary: true
                normalColor: "#B56A1F"
                hoverColor: "#A75F1A"
                pressedColor: "#965315"
                textColor: "#FFFFFF"
                borderColor: "#B56A1F"
                width: 132
                onClicked: {
                    root.visible = false
                    root.accepted(root.slotIndex, {
                        "cameraName": titleInput.text,
                        "ip": ipInput.text,
                        "username": userInput.text,
                        "password": passwordInput.text,
                        "rtspPort": root.numberOr(portInput.text, 554),
                        "channel": root.numberOr(channelInput.text, 1),
                        "mainStream": root.mainStream,
                        "tcpTransport": true,
                        "customUrl": customUrlInput.text,
                        "targetWidth": 640,
                        "targetHeight": 360
                    })
                }
            }
        }
    }
}
