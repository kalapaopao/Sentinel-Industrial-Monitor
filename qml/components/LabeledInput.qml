import QtQuick 2.15

Column {
    id: root

    property string label: ""
    property alias text: input.text
    property string placeholder: ""
    property bool password: false

    spacing: 7
    width: 260

    Text {
        text: root.label
        color: "#6E7178"
        font.pixelSize: 13
        font.weight: Font.Medium
    }

    Rectangle {
        width: parent.width
        height: 42
        radius: 12
        color: "#F6F7F9"
        border.color: input.activeFocus ? "#B56A1F" : "#E3E5EA"
        border.width: 1

        TextInput {
            id: input
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: 14
            anchors.rightMargin: 14
            color: "#24262B"
            font.pixelSize: 15
            selectByMouse: true
            echoMode: root.password ? TextInput.Password : TextInput.Normal
            clip: true
        }

        Text {
            anchors.left: input.left
            anchors.verticalCenter: parent.verticalCenter
            text: root.placeholder
            color: "#B0B3BA"
            font.pixelSize: 14
            visible: input.text.length === 0 && !input.activeFocus
        }
    }
}
