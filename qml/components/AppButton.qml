import QtQuick 2.15

Rectangle {
    id: root

    property string text: ""
    property color normalColor: "#FFFFFF"
    property color hoverColor: "#F2F3F5"
    property color pressedColor: "#E9EBEF"
    property color textColor: "#2B2B2F"
    property color borderColor: "#E2E4E8"
    property bool primary: false

    signal clicked()

    width: Math.max(96, label.implicitWidth + 32)
    height: 36
    radius: 12
    color: mouse.pressed ? pressedColor : (mouse.containsMouse ? hoverColor : normalColor)
    border.color: borderColor
    border.width: 1

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: root.textColor
        font.pixelSize: 14
        font.weight: root.primary ? Font.DemiBold : Font.Medium
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
