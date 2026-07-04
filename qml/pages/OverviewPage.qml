import QtQuick 2.15
import "../components"

Item {
    id: root

    property real designWidth: 1920
    property real designHeight: 1080
    property real uiScaleFactor: 0.94
    property real viewScale: Math.min(root.width / root.designWidth, root.height / root.designHeight) * root.uiScaleFactor
    property var slotModel
    property var logModel
    property var controller
    property int selectedSlot: -1

    signal addRequested(int slotIndex)
    signal releaseRequested(int slotIndex)
    signal openRequested(int slotIndex)
    signal clearLogsRequested()

    function slotX(index) {
        var xs = [38, 504, 972, 1436, 38, 506, 972, 1438]
        return xs[index]
    }

    function slotY(index) {
        var ys = [103, 102, 104, 103, 448.2, 449.2, 449.2, 449.2]
        return ys[index]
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

        Image {
            id: header
            x: 0
            y: 0
            source: "qrc:/stitch_demo/qt_quick3/assets/header.png"
        }

        Repeater {
            model: root.slotModel

            CameraSlot {
                x: root.slotX(index)
                y: root.slotY(index)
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

        Image {
            id: footer
            x: -32
            y: 802.41
            source: "qrc:/stitch_demo/qt_quick3/assets/footer.png"
        }

        Rectangle {
            x: 28
            y: 876
            width: 910
            height: 204
            color: "#F9F9F9"
        }

        ListView {
            x: 36
            y: 886
            width: 840
            height: 148
            clip: true
            spacing: 8
            model: root.logModel

            delegate: Row {
                width: ListView.view.width
                height: 22
                spacing: 26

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
                    width: 540
                    text: messageText
                    color: "#69625F"
                    font.family: "Consolas"
                    font.pixelSize: 13
                    elide: Text.ElideRight
                }
            }
        }

        MouseArea {
            x: 1520
            y: 12
            width: 180
            height: 58
            cursorShape: Qt.PointingHandCursor
            onClicked: root.clearLogsRequested()
        }

        MouseArea {
            x: 1810
            y: 840
            width: 86
            height: 54
            cursorShape: Qt.PointingHandCursor
            onClicked: root.clearLogsRequested()
        }
    }
}
