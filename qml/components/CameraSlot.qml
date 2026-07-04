import QtQuick 2.15

Rectangle {
    id: root

    property int slotIndex: 0
    property string slotNo: "01"
    property string title: "通道 01 - 空置"
    property string status: "empty"
    property string detail: "等待相机接入..."
    property bool connected: false
    property int revision: 0
    property bool selected: false
    property var controller

    readonly property real innerMargin: Math.max(8, Math.min(12, width * 0.026))
    readonly property real footerHeight: Math.max(40, Math.min(52, height * 0.15))
    readonly property real videoRadius: Math.max(14, Math.min(20, width * 0.043))

    signal addRequested(int slotIndex)
    signal releaseRequested(int slotIndex)
    signal openRequested(int slotIndex)

    color: "#FFFFFF"
    radius: 20
    border.width: selected ? 2 : 1
    border.color: selected ? "#B56A1F" : "#28D9C3AD"
    clip: true

    Rectangle {
        anchors.fill: parent
        anchors.margins: selected ? 2 : 0
        radius: root.radius
        color: "#FFFFFF"
    }

    Rectangle {
        id: videoFrame
        x: root.innerMargin
        y: root.innerMargin
        width: parent.width - root.innerMargin * 2
        height: Math.max(128, parent.height - root.innerMargin * 2 - root.footerHeight)
        radius: root.videoRadius
        color: connected ? "#101216" : "#F0F0F1"
        border.width: connected ? 0 : 1
        border.color: "#EFEAE6"
        clip: true

        Image {
            id: liveFrame
            anchors.fill: parent
            source: connected && root.controller ? root.controller.frameSource(root.slotIndex, root.revision) : ""
            sourceSize.width: Math.max(1, width)
            sourceSize.height: Math.max(1, height)
            cache: false
            asynchronous: false
            fillMode: Image.Stretch
            visible: connected
            opacity: status === Image.Ready ? 1 : 0.96
        }

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: "#00000000"
            border.width: connected ? 0 : 1
            border.color: "#ECE7E2"
        }

        Row {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.leftMargin: 12
            anchors.topMargin: 12
            spacing: 6

            Rectangle {
                width: camLabel.implicitWidth + 18
                height: 24
                radius: 8
                color: connected ? "#CC15171B" : "#E5E6E8"

                Text {
                    id: camLabel
                    anchors.centerIn: parent
                    text: "CAM_" + root.slotNo
                    color: connected ? "#FFFFFF" : "#8F939B"
                    font.pixelSize: 12
                    font.weight: Font.Bold
                }
            }

            Rectangle {
                width: statusLabel.implicitWidth + 16
                height: 24
                radius: 8
                color: root.status === "online" ? "#B56A1F" : (root.status === "error" ? "#C74432" : "#E8DCD0")
                visible: root.connected || root.status === "connecting" || root.status === "error"

                Text {
                    id: statusLabel
                    anchors.centerIn: parent
                    text: root.status === "online" ? "实时" : (root.status === "error" ? "离线" : "连接")
                    color: root.status === "connecting" ? "#954A00" : "#FFFFFF"
                    font.pixelSize: 12
                    font.weight: Font.Bold
                }
            }
        }

        Column {
            anchors.centerIn: parent
            spacing: 8
            visible: !root.connected

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "▱"
                color: "#E5DCD4"
                font.pixelSize: Math.max(34, Math.min(48, root.width * 0.1))
                font.weight: Font.Light
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.status === "error" ? "连接失败" : (root.status === "connecting" ? "正在接入..." : "等待相机接入...")
                color: root.status === "error" ? "#C74432" : "#B7B0AA"
                font.pixelSize: Math.max(13, Math.min(17, root.width * 0.04))
                font.weight: Font.Medium
            }

            Text {
                width: Math.min(parent.parent.width - 48, 260)
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.detail
                color: "#C2BDB8"
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            cursorShape: root.connected ? Qt.PointingHandCursor : Qt.ArrowCursor
            onDoubleClicked: {
                if (root.connected) {
                    root.openRequested(root.slotIndex)
                }
            }
        }
    }

    Text {
        x: root.innerMargin + 12
        y: videoFrame.y + videoFrame.height + Math.max(10, root.footerHeight * 0.2)
        width: actionButton.x - x - 12
        height: 22
        text: root.title
        color: root.connected ? "#1F2024" : "#B8B2AE"
        font.pixelSize: Math.max(12, Math.min(15, root.width * 0.034))
        font.weight: Font.Bold
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }

    Rectangle {
        id: actionButton
        width: 32
        height: 32
        x: parent.width - root.innerMargin - width - 8
        y: videoFrame.y + videoFrame.height + Math.max(6, (root.footerHeight - height) / 2)
        radius: 16
        color: actionMouse.containsMouse ? "#F3DDC7" : "#FBF0E5"

        Text {
            anchors.centerIn: parent
            text: root.connected ? "-" : "+"
            color: "#B56A1F"
            font.pixelSize: 19
            font.weight: Font.Medium
        }

        MouseArea {
            id: actionMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                if (root.connected) {
                    root.releaseRequested(root.slotIndex)
                } else {
                    root.addRequested(root.slotIndex)
                }
            }
        }
    }
}
