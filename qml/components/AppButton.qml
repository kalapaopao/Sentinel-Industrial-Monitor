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
    property int fontPixelSize: 14
    property string fontFamily: ""
    property int labelWeight: root.primary ? Font.DemiBold : Font.Medium

    signal clicked()

    width: Math.max(96, label.implicitWidth + 32)
    height: 36
    radius: 12
    opacity: enabled ? 1.0 : 0.55
    color: mouse.pressed ? pressedColor : (mouse.containsMouse ? hoverColor : normalColor)
    border.color: borderColor
    border.width: 1

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: root.textColor
        font.pixelSize: root.fontPixelSize
        font.family: root.fontFamily
        font.weight: root.labelWeight
        elide: Text.ElideRight
        width: Math.max(0, parent.width - 18)
        horizontalAlignment: Text.AlignHCenter
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        enabled: root.enabled
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
