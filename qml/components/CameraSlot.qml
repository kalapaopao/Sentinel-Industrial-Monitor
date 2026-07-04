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

    signal addRequested(int slotIndex)
    signal releaseRequested(int slotIndex)
    signal openRequested(int slotIndex)

    width: 442
    height: 345
    color: "transparent"

    Rectangle {
        anchors.fill: parent
        radius: 20
        color: "#FFFFFF"
        border.width: 1
        border.color: "#26D9C3AD"
    }

    Image {
        anchors.fill: parent
        source: root.slotIndex === 1
                ? "qrc:/stitch_demo/qt_quick3/assets/monitor_card_squircle_bg_white_p_2_flex_flex_col_1.png"
                : (root.slotIndex === 3
                   ? "qrc:/stitch_demo/qt_quick3/assets/monitor_card_squircle_bg_white_p_2_flex_flex_col_3.png"
                   : "qrc:/stitch_demo/qt_quick3/assets/monitor_card_squircle_bg_white_p_2_flex_flex_col_2.png")
        fillMode: Image.Stretch
        visible: !connected && !selected
    }

    Rectangle {
        anchors.fill: parent
        radius: 20
        color: "#00FFFFFF"
        border.width: selected ? 3 : 0
        border.color: "#B56A1F"
        visible: selected
    }

    Rectangle {
        id: videoFrame
        x: 10
        y: 10
        width: 422
        height: 273
        radius: 18
        color: connected ? "#101216" : "#F0F0F1"
        clip: true

        Image {
            anchors.fill: parent
            source: connected && root.controller ? root.controller.frameSource(root.slotIndex, root.revision) : ""
            cache: false
            asynchronous: true
            fillMode: Image.PreserveAspectCrop
            visible: connected
        }

        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.leftMargin: 14
            anchors.topMargin: 12
            width: camLabel.implicitWidth + 18
            height: 24
            radius: 7
            color: connected ? "#CC15171B" : "#E5E6E8"

            Text {
                id: camLabel
                anchors.centerIn: parent
                text: "CAM_" + root.slotNo
                color: connected ? "#FFFFFF" : "#8F939B"
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.leftMargin: 88
            anchors.topMargin: 12
            width: statusLabel.implicitWidth + 16
            height: 24
            radius: 7
            color: status === "online" ? "#B56A1F" : (status === "error" ? "#C74432" : "#E8DCD0")
            visible: connected || status === "connecting" || status === "error"

            Text {
                id: statusLabel
                anchors.centerIn: parent
                text: status === "online" ? "实时" : (status === "error" ? "离线" : "连接")
                color: "#FFFFFF"
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
        }

        Column {
            anchors.centerIn: parent
            spacing: 12
            visible: !connected

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: status === "error" ? "连接失败" : (status === "connecting" ? "正在接入..." : "等待相机接入...")
                color: status === "error" ? "#C74432" : "#B7B0AA"
                font.pixelSize: 17
                font.weight: Font.Medium
            }

            Text {
                width: 250
                anchors.horizontalCenter: parent.horizontalCenter
                text: detail
                color: "#C2BDB8"
                font.pixelSize: 12
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            cursorShape: connected ? Qt.PointingHandCursor : Qt.ArrowCursor
            onDoubleClicked: {
                if (connected) {
                    root.openRequested(root.slotIndex)
                }
            }
        }
    }

    Rectangle {
        x: 20
        y: 292
        width: 348
        height: 38
        color: "#FFFFFF"
    }

    Text {
        x: 24
        y: 302
        width: 340
        height: 20
        text: root.title
        color: connected ? "#1F2024" : "#B8B2AE"
        font.pixelSize: 15
        font.weight: Font.DemiBold
        elide: Text.ElideRight
    }

    Rectangle {
        id: actionButton
        x: 390
        y: 292
        width: 32
        height: 32
        radius: 16
        color: actionMouse.containsMouse ? "#F3DDC7" : "#FBF0E5"

        Text {
            anchors.centerIn: parent
            text: connected ? "-" : "+"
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
                if (connected) {
                    root.releaseRequested(root.slotIndex)
                } else {
                    root.addRequested(root.slotIndex)
                }
            }
        }
    }
}
