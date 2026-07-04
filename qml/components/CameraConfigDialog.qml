import QtQuick 2.15
import "."

Item {
    id: root

    property int slotIndex: -1
    property string accessMode: "template"
    property string streamMode: "sub"
    property bool tcpTransport: true

    signal accepted(int slotIndex, var config)
    signal cancelled()

    visible: false
    anchors.fill: parent

    function openForSlot(index) {
        var config = cameraController.defaultConfig()
        root.slotIndex = index
        root.accessMode = "template"
        root.streamMode = "sub"
        root.tcpTransport = true
        titleInput.text = "CAM " + ("0" + (index + 1)).slice(-2)
        ipInput.text = config.ip
        portInput.text = config.rtspPort
        userInput.text = config.username
        passwordInput.text = config.password
        channelInput.text = config.channel
        customUrlInput.text = config.customUrl
        root.visible = true
        ipInput.forceActiveFocus()
    }

    function numberOr(text, fallbackValue) {
        var value = parseInt(text)
        return isNaN(value) ? fallbackValue : value
    }

    function accessButtonColor(mode) {
        return root.accessMode === mode ? "#B56A1F" : "#F6F3F0"
    }

    function accessTextColor(mode) {
        return root.accessMode === mode ? "#FFFFFF" : "#6B625B"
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
        width: Math.min(760, parent.width - 48)
        height: Math.min(680, parent.height - 48)
        radius: 28
        color: "#FFFFFF"
        anchors.centerIn: parent
        border.color: "#ECE7E2"
        border.width: 1
        clip: true

        MouseArea {
            anchors.fill: parent
        }

        Text {
            id: title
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
            anchors.left: title.left
            anchors.top: title.bottom
            anchors.topMargin: 8
            text: "优先使用已知 RTSP 模板，后续可接入 ONVIF 自动发现。主页默认使用子码流预览。"
            color: "#858890"
            font.pixelSize: 13
            elide: Text.ElideRight
            width: parent.width - 64
        }

        Row {
            id: modeRow
            anchors.left: parent.left
            anchors.leftMargin: 32
            anchors.right: parent.right
            anchors.rightMargin: 32
            anchors.top: parent.top
            anchors.topMargin: 86
            spacing: 10

            Repeater {
                model: [
                    { key: "template", label: "RTSP 模板" },
                    { key: "custom", label: "自定义 URL" },
                    { key: "onvif", label: "ONVIF 预留" }
                ]

                Rectangle {
                    width: (modeRow.width - 20) / 3
                    height: 38
                    radius: 14
                    color: modelData.key === "onvif" ? "#F7F7F8" : root.accessButtonColor(modelData.key)
                    border.color: modelData.key === "onvif" ? "#E5E5E6" : "#00FFFFFF"
                    opacity: modelData.key === "onvif" ? 0.65 : 1.0

                    Text {
                        anchors.centerIn: parent
                        text: modelData.label
                        color: modelData.key === "onvif" ? "#9A9A9E" : root.accessTextColor(modelData.key)
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        enabled: modelData.key !== "onvif"
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: root.accessMode = modelData.key
                    }
                }
            }
        }

        Grid {
            id: inputGrid
            anchors.left: parent.left
            anchors.leftMargin: 32
            anchors.right: parent.right
            anchors.rightMargin: 32
            anchors.top: modeRow.bottom
            anchors.topMargin: 22
            columns: 2
            columnSpacing: 24
            rowSpacing: 16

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
            id: optionColumn
            anchors.left: parent.left
            anchors.leftMargin: 32
            anchors.right: parent.right
            anchors.rightMargin: 32
            anchors.top: inputGrid.bottom
            anchors.topMargin: 18
            spacing: 16

            Row {
                width: parent.width
                spacing: 18

                Text {
                    width: 80
                    height: 38
                    verticalAlignment: Text.AlignVCenter
                    text: "码流策略"
                    color: "#6E7178"
                    font.pixelSize: 14
                    font.weight: Font.Medium
                }

                Rectangle {
                    width: 286
                    height: 38
                    radius: 14
                    color: "#F4F5F7"

                    Rectangle {
                        x: root.streamMode === "main" ? 96 : (root.streamMode === "sub" ? 4 : 188)
                        y: 4
                        width: 94
                        height: 30
                        radius: 11
                        color: "#B56A1F"
                        Behavior on x { NumberAnimation { duration: 120 } }
                    }

                    Repeater {
                        model: [
                            { key: "sub", label: "预览" },
                            { key: "main", label: "高清" },
                            { key: "auto", label: "自动" }
                        ]

                        Text {
                            x: index * 94
                            width: index === 2 ? 98 : 94
                            height: parent.height
                            text: modelData.label
                            color: root.streamMode === modelData.key ? "#FFFFFF" : "#777B83"
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: function(mouse) {
                            if (mouse.x < 94) {
                                root.streamMode = "sub"
                            } else if (mouse.x < 188) {
                                root.streamMode = "main"
                            } else {
                                root.streamMode = "auto"
                            }
                        }
                    }
                }

                Text {
                    width: 58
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
                placeholder: root.accessMode === "custom" ? "rtsp://..." : "可选；留空则按 IP/端口/账号模板生成"
                width: parent.width
            }

            Text {
                width: parent.width
                text: root.accessMode === "custom"
                      ? "当前会优先使用完整 RTSP URL，IP/端口仅用于界面记录。"
                      : "模板规则：rtsp://IP:端口/user=用户名&password=密码&channel=通道&stream=0/1.sdp?"
                color: "#9A928D"
                font.pixelSize: 12
                elide: Text.ElideRight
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
                        "accessMode": root.accessMode,
                        "cameraName": titleInput.text,
                        "ip": ipInput.text,
                        "username": userInput.text,
                        "password": passwordInput.text,
                        "rtspPort": root.numberOr(portInput.text, 554),
                        "channel": root.numberOr(channelInput.text, 1),
                        "mainStream": root.streamMode === "main",
                        "streamMode": root.streamMode,
                        "tcpTransport": root.tcpTransport,
                        "customUrl": root.accessMode === "custom" ? customUrlInput.text : customUrlInput.text,
                        "targetWidth": 640,
                        "targetHeight": 360
                    })
                }
            }
        }
    }
}
