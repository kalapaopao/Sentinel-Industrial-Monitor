import QtQuick 2.15

Rectangle {
    id: root

    property string slotNo: "SLOT 01"
    property string stepName: ""
    property string result: "PASS"
    property real confidence: 0.97
    property real threshold: 0.85
    property int slotIndex: 0
    property url imageSource: ""
    property bool imageReady: false
    property string timestamp: "--"

    signal closeRequested()

    anchors.fill: parent
    color: "#D91E293B"
    visible: false
    opacity: visible ? 1 : 0
    z: 200

    Behavior on opacity { NumberAnimation { duration: 180 } }

    MouseArea {
        anchors.fill: parent
        onClicked: root.closeRequested()
    }

    Rectangle {
        id: dialog
        width: Math.min(860, parent.width - 64)
        height: Math.min(700, parent.height - 64)
        anchors.centerIn: parent
        radius: 12
        color: "#FFFFFF"
        border.color: "#C3C6D7"
        scale: root.visible ? 1 : 0.97
        clip: true

        Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

        MouseArea {
            anchors.fill: parent
            onClicked: {}
        }

        Rectangle {
            id: dialogHeader
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 70
            color: root.result === "PASS" ? "#ECFDF5" : "#FFF1F2"
            border.color: root.result === "PASS" ? "#A7F3D0" : "#FECDD3"

            Rectangle {
                x: 20
                width: 36
                height: 36
                radius: 8
                anchors.verticalCenter: parent.verticalCenter
                color: root.result === "PASS" ? "#D1FAE5" : "#FFE4E6"

                LineIcon {
                    anchors.centerIn: parent
                    width: 21
                    height: 21
                    name: root.result === "PASS" ? "check" : "x"
                    iconColor: root.result === "PASS" ? "#059669" : "#E11D48"
                }
            }

            Column {
                x: 70
                anchors.verticalCenter: parent.verticalCenter
                spacing: 5

                Row {
                    spacing: 8

                    Text {
                        text: root.slotNo
                        color: "#475569"
                        font.family: "monospace"
                        font.pixelSize: 10
                        font.bold: true
                    }

                    Text {
                        text: "通道: CAM_01  |  IP: 192.168.1.10"
                        color: "#64748B"
                        font.family: "monospace"
                        font.pixelSize: 9
                        font.bold: true
                    }
                }

                Text {
                    text: "工业视觉 AI 诊断分析报告与决策数据"
                    color: "#1E293B"
                    font.pixelSize: 15
                    font.bold: true
                }
            }

            Rectangle {
                width: 34
                height: 34
                radius: 6
                anchors.right: parent.right
                anchors.rightMargin: 18
                anchors.verticalCenter: parent.verticalCenter
                color: closeMouse.containsMouse ? "#E2E8F0" : "transparent"

                LineIcon {
                    anchors.centerIn: parent
                    width: 18
                    height: 18
                    name: "close"
                    iconColor: "#64748B"
                }

                MouseArea {
                    id: closeMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.closeRequested()
                }
            }
        }

        Column {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: dialogHeader.bottom
            anchors.bottom: dialogFooter.top
            anchors.margins: 20
            spacing: 12

            Row {
                width: parent.width
                height: 20

                Text {
                    text: "采集工件高分辨率快照 (Captured Inspection Frame)"
                    color: "#475569"
                    font.pixelSize: 11
                    font.bold: true
                }

                Text {
                    width: parent.width - x
                    text: "1024 x 768 PX  |  12-BIT RAW  |  工业相机"
                    color: "#64748B"
                    horizontalAlignment: Text.AlignRight
                    font.family: "monospace"
                    font.pixelSize: 9
                    font.bold: true
                }
            }

            Rectangle {
                width: Math.min(640, parent.width)
                height: Math.min(330, parent.height * 0.52)
                anchors.horizontalCenter: parent.horizontalCenter
                radius: 8
                color: "#070B12"
                border.color: "#CBD5E1"
                clip: true

                InspectionThumbnail {
                    anchors.fill: parent
                    anchors.margins: 1
                    slotIndex: root.slotIndex
                    state: root.result
                    imageSource: root.imageSource
                    imageReady: root.imageReady
                }
            }

            Rectangle {
                width: parent.width
                height: Math.max(150, parent.height - y)
                radius: 8
                color: root.result === "PASS" ? "#F8FFFC" : "#FFFAFA"
                border.color: root.result === "PASS" ? "#A7F3D0" : "#FECDD3"

                Column {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 11

                    Row {
                        width: parent.width
                        height: 24

                        Text {
                            text: "当前检测工序："
                            color: "#64748B"
                            font.pixelSize: 11
                            font.bold: true
                        }
                        Text {
                            text: root.stepName
                            color: "#1E293B"
                            font.pixelSize: 12
                            font.bold: true
                        }
                        Text {
                            width: parent.width - x
                            text: root.result === "PASS" ? "诊断结论：合格（PASS）" : "诊断结论：不合格（NG）"
                            color: root.result === "PASS" ? "#047857" : "#BE123C"
                            horizontalAlignment: Text.AlignRight
                            font.pixelSize: 11
                            font.bold: true
                        }
                    }

                    Row {
                        width: parent.width

                        Text {
                            text: "实测置信度："
                            color: "#334155"
                            font.pixelSize: 11
                            font.bold: true
                        }
                        Text {
                            text: (root.confidence * 100).toFixed(1) + "%"
                            color: root.result === "PASS" ? "#059669" : "#E11D48"
                            font.family: "monospace"
                            font.pixelSize: 13
                            font.bold: true
                        }
                        Text {
                            text: "    判定阈值：" + (root.threshold * 100).toFixed(0) + "%"
                            color: "#475569"
                            font.pixelSize: 11
                            font.bold: true
                        }
                    }

                    Rectangle {
                        width: parent.width
                        height: 8
                        radius: 4
                        color: "#E2E8F0"

                        Rectangle {
                            width: parent.width * root.confidence
                            height: parent.height
                            radius: 4
                            color: root.result === "PASS" ? "#10B981" : "#EF4444"
                        }

                        Rectangle {
                            x: parent.width * root.threshold
                            y: -2
                            width: 2
                            height: 12
                            color: "#EF4444"
                        }
                    }

                    Text {
                        width: parent.width
                        text: root.result === "PASS"
                              ? "判定说明：模型置信度高于预设阈值，目标区域与 SOP 标准位置匹配。"
                              : "失效原因：检测区域存在异物或位置偏差，模型置信度未达到判定阈值。"
                        color: "#334155"
                        font.pixelSize: 11
                        font.bold: true
                        wrapMode: Text.Wrap
                    }
                }
            }
        }

        Rectangle {
            id: dialogFooter
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 44
            color: "#F8FAFC"
            border.color: "#E2E8F0"

            Row {
                anchors.fill: parent
                anchors.leftMargin: 18
                anchors.rightMargin: 18

                LineIcon {
                    width: 14
                    height: 14
                    anchors.verticalCenter: parent.verticalCenter
                    name: "clock"
                    iconColor: "#64748B"
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "  工件快照采集时间：" + root.timestamp
                    color: "#64748B"
                    font.family: "monospace"
                    font.pixelSize: 10
                    font.bold: true
                }

                Text {
                    width: parent.width - x
                    anchors.verticalCenter: parent.verticalCenter
                    text: "SOP 自动化视觉检测上位机控制协议 . V4.2"
                    color: "#94A3B8"
                    horizontalAlignment: Text.AlignRight
                    font.family: "monospace"
                    font.pixelSize: 10
                    font.bold: true
                }
            }
        }
    }
}
