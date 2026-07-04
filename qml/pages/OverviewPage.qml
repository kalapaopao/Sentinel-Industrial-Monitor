import QtQuick 2.15
import "../components"

Item {
    id: root

    property var slotModel
    property var logModel
    property var controller
    property int selectedSlot: -1

    property real pageMargin: Math.max(36, Math.min(52, width * 0.036))
    property real headerHeight: 88
    property real footerGap: Math.max(18, Math.min(24, height * 0.024))
    property real bottomPadding: Math.max(18, Math.min(30, height * 0.03))
    property real columnGap: Math.max(18, Math.min(28, width * 0.018))
    property real rowGap: Math.max(18, Math.min(24, height * 0.024))
    property real gridTop: headerHeight + Math.max(14, height * 0.016)
    property real cardWidthBySpace: (width - pageMargin * 2 - columnGap * 3) / 4
    property real cardWidth: Math.max(236, cardWidthBySpace)
    property real cardHeight: Math.max(190, cardWidth * 0.78)
    property real gridWidth: cardWidth * 4 + columnGap * 3
    property real gridX: pageMargin
    property real footerY: gridTop + cardHeight * 2 + rowGap + footerGap
    property real footerHeight: Math.max(150, height - footerY - bottomPadding)

    signal addRequested(int slotIndex)
    signal releaseRequested(int slotIndex)
    signal openRequested(int slotIndex)
    signal clearLogsRequested()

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

        Column {
            anchors.left: parent.left
            anchors.leftMargin: root.pageMargin
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2

            Row {
                spacing: 12

                Text {
                    text: "Sentinel Industrial Monitor"
                    color: "#954A00"
                    font.pixelSize: Math.max(20, Math.min(28, root.width * 0.018))
                    font.weight: Font.Black
                }

                Rectangle {
                    width: 76
                    height: 22
                    radius: 11
                    color: "#F5E7D8"
                    anchors.verticalCenter: parent.verticalCenter

                    Text {
                        anchors.centerIn: parent
                        text: "V4.2.0 PRO"
                        color: "#954A00"
                        font.pixelSize: 10
                        font.weight: Font.Bold
                    }
                }
            }

            Text {
                text: "系统就绪"
                color: "#9B928B"
                font.pixelSize: 12
                font.weight: Font.Medium
            }
        }

        Row {
            x: root.width - root.pageMargin - implicitWidth
            anchors.verticalCenter: parent.verticalCenter
            spacing: 12

            AppButton {
                width: 132
                height: 44
                text: "启动服务"
                normalColor: "#A85F00"
                hoverColor: "#954A00"
                pressedColor: "#7F3F00"
                textColor: "#FFFFFF"
                borderColor: "#A85F00"
                primary: true
            }

            AppButton {
                width: 116
                height: 44
                text: "清空所有窗口"
                normalColor: "#F4F2F1"
                hoverColor: "#ECE8E5"
                textColor: "#5C514A"
                borderColor: "#E6E1DD"
                onClicked: root.clearLogsRequested()
            }

            Repeater {
                model: [ "⌕","⚙" ]

                Rectangle {
                    width: 34
                    height: 34
                    radius: 17
                    color: "#00FFFFFF"

                    Text {
                        anchors.centerIn: parent
                        text: modelData
                        color: "#51463F"
                        font.pixelSize: 21
                        font.weight: Font.Medium
                    }
                }
            }
        }
    }

    Grid {
        id: slotGrid
        x: root.gridX
        y: root.gridTop
        columns: 4
        rows: 2
        columnSpacing: root.columnGap
        rowSpacing: root.rowGap

        Repeater {
            model: root.slotModel

            CameraSlot {
                width: root.cardWidth
                height: root.cardHeight
                slotIndex: index
                slotNo: model.slotNo
                title: model.title
                status: model.status
                detail: model.detail
                connected: model.connected
                revision: model.revision
                controller: root.controller
                selected: root.selectedSlot === index
                onAddRequested: function(slotIndex) { root.addRequested(slotIndex) }
                onReleaseRequested: function(slotIndex) { root.releaseRequested(slotIndex) }
                onOpenRequested: function(slotIndex) { root.openRequested(slotIndex) }
            }
        }
    }

    Rectangle {
        id: logPanel
        x: root.pageMargin
        y: root.footerY
        width: root.width - root.pageMargin * 2
        height: root.footerHeight
        radius: 24
        color: "#FFFFFF"
        border.width: 1
        border.color: "#EEE8E3"
        clip: true

        Row {
            x: 24
            y: 16
            spacing: 14

            Text {
                text: "运行日志控制台"
                color: "#6D625B"
                font.pixelSize: 13
                font.weight: Font.Bold
            }

            Rectangle {
                width: 96
                height: 22
                radius: 11
                color: "#F4EEE9"

                Text {
                    anchors.centerIn: parent
                    text: "LIVE STREAMING"
                    color: "#A85F00"
                    font.pixelSize: 9
                    font.weight: Font.Bold
                }
            }
        }

        ListView {
            x: 24
            y: 48
            width: Math.min(parent.width * 0.56, 760)
            height: parent.height - 60
            clip: true
            spacing: 5
            model: root.logModel

            delegate: Row {
                width: ListView.view.width
                height: 19
                spacing: 20

                Text {
                    width: 94
                    text: "[" + timeText + "]"
                    color: "#A8A1A0"
                    font.family: "Consolas"
                    font.pixelSize: 11
                }

                Text {
                    width: 88
                    text: typeText
                    color: typeText === "ERROR" ? "#D9534F" : "#A65F18"
                    font.family: "Consolas"
                    font.pixelSize: 11
                    font.weight: Font.Bold
                }

                Text {
                    width: Math.max(80, parent.width - 226)
                    text: messageText
                    color: "#69625F"
                    font.family: "Consolas"
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }
            }
        }

        Row {
            x: parent.width - 24 - implicitWidth
            anchors.top: parent.top
            anchors.topMargin: 28
            spacing: 16

            Rectangle {
                width: Math.max(260, Math.min(360, root.width * 0.25))
                height: 40
                radius: 14
                color: "#F8F7F6"
                border.color: "#E9E3DE"

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 18
                    anchors.verticalCenter: parent.verticalCenter
                    text: "输入测试指令..."
                    color: "#AAA19B"
                    font.pixelSize: 12
                }
            }

            AppButton {
                width: 88
                height: 40
                text: "发送"
                normalColor: "#A85F00"
                hoverColor: "#954A00"
                textColor: "#FFFFFF"
                borderColor: "#A85F00"
                primary: true
            }

            AppButton {
                width: 78
                height: 40
                text: "导出"
                normalColor: "#FFFFFF"
                hoverColor: "#F6F4F2"
                textColor: "#6E625A"
                borderColor: "#E9E3DE"
            }

            AppButton {
                width: 78
                height: 40
                text: "清空"
                normalColor: "#FFF2F2"
                hoverColor: "#FFE8E8"
                textColor: "#D9534F"
                borderColor: "#F4D1D1"
                onClicked: root.clearLogsRequested()
            }
        }
    }
}
