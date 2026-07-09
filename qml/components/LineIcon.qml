import QtQuick 2.15

Item {
    id: root

    property string name: "circle"
    property color iconColor: "#334155"
    property real lineWidth: 1.8

    implicitWidth: 18
    implicitHeight: 18

    onNameChanged: canvas.requestPaint()
    onIconColorChanged: canvas.requestPaint()
    onLineWidthChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        anchors.fill: parent
        antialiasing: true

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            var sx = width / 24
            var sy = height / 24
            ctx.save()
            ctx.scale(sx, sy)
            ctx.strokeStyle = root.iconColor
            ctx.fillStyle = root.iconColor
            ctx.lineWidth = root.lineWidth
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            function line(x1, y1, x2, y2) {
                ctx.beginPath()
                ctx.moveTo(x1, y1)
                ctx.lineTo(x2, y2)
                ctx.stroke()
            }

            function circle(x, y, radius) {
                ctx.beginPath()
                ctx.arc(x, y, radius, 0, Math.PI * 2)
                ctx.stroke()
            }

            function rect(x, y, w, h) {
                ctx.strokeRect(x, y, w, h)
            }

            if (root.name === "camera") {
                rect(3, 7, 18, 12)
                line(8, 7, 10, 4)
                line(10, 4, 14, 4)
                line(14, 4, 16, 7)
                circle(12, 13, 3.5)
            } else if (root.name === "pause") {
                rect(6, 4, 4, 16)
                rect(14, 4, 4, 16)
            } else if (root.name === "play") {
                ctx.beginPath()
                ctx.moveTo(7, 4)
                ctx.lineTo(19, 12)
                ctx.lineTo(7, 20)
                ctx.closePath()
                ctx.stroke()
            } else if (root.name === "bell") {
                ctx.beginPath()
                ctx.moveTo(6, 16)
                ctx.lineTo(8, 14)
                ctx.lineTo(8, 10)
                ctx.arc(12, 10, 4, Math.PI, 0)
                ctx.lineTo(16, 14)
                ctx.lineTo(18, 16)
                ctx.closePath()
                ctx.stroke()
                line(10, 19, 14, 19)
            } else if (root.name === "settings") {
                circle(12, 12, 3)
                circle(12, 12, 7)
                line(12, 2, 12, 5)
                line(12, 19, 12, 22)
                line(2, 12, 5, 12)
                line(19, 12, 22, 12)
                line(5, 5, 7, 7)
                line(17, 17, 19, 19)
                line(19, 5, 17, 7)
                line(7, 17, 5, 19)
            } else if (root.name === "activity") {
                ctx.beginPath()
                ctx.moveTo(2, 13)
                ctx.lineTo(6, 13)
                ctx.lineTo(9, 4)
                ctx.lineTo(13, 20)
                ctx.lineTo(16, 10)
                ctx.lineTo(19, 13)
                ctx.lineTo(22, 13)
                ctx.stroke()
            } else if (root.name === "workflow") {
                circle(6, 5, 2)
                circle(18, 12, 2)
                circle(6, 19, 2)
                line(8, 5, 11, 5)
                line(11, 5, 11, 19)
                line(11, 12, 16, 12)
                line(8, 19, 11, 19)
            } else if (root.name === "terminal") {
                rect(3, 4, 18, 16)
                line(7, 9, 10, 12)
                line(10, 12, 7, 15)
                line(13, 15, 17, 15)
            } else if (root.name === "check") {
                circle(12, 12, 9)
                ctx.beginPath()
                ctx.moveTo(7.5, 12)
                ctx.lineTo(10.5, 15)
                ctx.lineTo(16.8, 8.5)
                ctx.stroke()
            } else if (root.name === "x") {
                circle(12, 12, 9)
                line(8.5, 8.5, 15.5, 15.5)
                line(15.5, 8.5, 8.5, 15.5)
            } else if (root.name === "refresh") {
                ctx.beginPath()
                ctx.arc(12, 12, 7, -0.7, Math.PI * 1.25)
                ctx.stroke()
                line(5, 8, 5, 14)
                line(5, 8, 10, 8)
                ctx.beginPath()
                ctx.arc(12, 12, 7, 2.45, Math.PI * 2.25)
                ctx.stroke()
                line(19, 16, 19, 10)
                line(19, 16, 14, 16)
            } else if (root.name === "globe") {
                circle(12, 12, 9)
                ctx.beginPath()
                ctx.save()
                ctx.translate(12, 12)
                ctx.scale(0.45, 1)
                ctx.arc(0, 0, 9, 0, Math.PI * 2)
                ctx.restore()
                ctx.stroke()
                line(3, 12, 21, 12)
            } else if (root.name === "cpu") {
                rect(6, 6, 12, 12)
                rect(9, 9, 6, 6)
                for (var p = 8; p <= 16; p += 4) {
                    line(p, 3, p, 6)
                    line(p, 18, p, 21)
                    line(3, p, 6, p)
                    line(18, p, 21, p)
                }
            } else if (root.name === "clock") {
                circle(12, 12, 9)
                line(12, 7, 12, 12)
                line(12, 12, 16, 14)
            } else if (root.name === "download") {
                line(12, 3, 12, 15)
                line(7, 10, 12, 15)
                line(17, 10, 12, 15)
                line(4, 20, 20, 20)
            } else if (root.name === "trash") {
                rect(6, 7, 12, 14)
                line(4, 7, 20, 7)
                line(9, 4, 15, 4)
                line(10, 11, 10, 17)
                line(14, 11, 14, 17)
            } else if (root.name === "send") {
                ctx.beginPath()
                ctx.moveTo(3, 4)
                ctx.lineTo(21, 12)
                ctx.lineTo(3, 20)
                ctx.lineTo(7, 12)
                ctx.closePath()
                ctx.stroke()
                line(7, 12, 21, 12)
            } else if (root.name === "close") {
                line(5, 5, 19, 19)
                line(19, 5, 5, 19)
            } else {
                circle(12, 12, 8)
            }
            ctx.restore()
        }
    }
}
