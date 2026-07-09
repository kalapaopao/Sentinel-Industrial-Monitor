import QtQuick 2.15

Rectangle {
    id: root

    property int slotIndex: 0
    property string state: "WAIT"
    property url imageSource: ""
    property bool imageReady: false
    property color accentColor: state === "PASS" ? "#10B981"
                                                : (state === "NG" ? "#EF4444"
                                                                  : (state === "RUNNING" ? "#2563EB" : "#94A3B8"))
    property real scanPosition: 0

    radius: 4
    color: "#0D1522"
    border.width: 1
    border.color: state === "WAIT" ? "#334155" : accentColor
    clip: true

    Image {
        anchors.fill: parent
        source: root.imageReady ? root.imageSource : ""
        fillMode: Image.PreserveAspectCrop
        opacity: root.imageReady ? 0.22 : 0
        visible: opacity > 0
        cache: false
    }

    onSlotIndexChanged: drawing.requestPaint()
    onStateChanged: drawing.requestPaint()
    onAccentColorChanged: drawing.requestPaint()
    onScanPositionChanged: drawing.requestPaint()

    Canvas {
        id: drawing
        anchors.fill: parent
        opacity: root.state === "WAIT" ? 0.35 : 0.92
        antialiasing: true

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            var sx = width / 100
            var sy = height / 70
            ctx.save()
            ctx.scale(sx, sy)
            ctx.lineWidth = 0.7
            ctx.strokeStyle = "rgba(148,163,184,0.16)"

            for (var x = 10; x < 100; x += 10) {
                ctx.beginPath()
                ctx.moveTo(x, 0)
                ctx.lineTo(x, 70)
                ctx.stroke()
            }
            for (var y = 10; y < 70; y += 10) {
                ctx.beginPath()
                ctx.moveTo(0, y)
                ctx.lineTo(100, y)
                ctx.stroke()
            }

            ctx.strokeStyle = root.accentColor
            ctx.lineWidth = 1.2
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            function rect(x, y, w, h) {
                ctx.strokeRect(x, y, w, h)
            }
            function circle(x, y, r) {
                ctx.beginPath()
                ctx.arc(x, y, r, 0, Math.PI * 2)
                ctx.stroke()
            }
            function line(x1, y1, x2, y2) {
                ctx.beginPath()
                ctx.moveTo(x1, y1)
                ctx.lineTo(x2, y2)
                ctx.stroke()
            }

            if (root.slotIndex === 0) {
                rect(34, 18, 32, 32)
                rect(43, 26, 14, 14)
                for (var i = 0; i < 4; ++i) {
                    line(39 + i * 7, 22, 39 + i * 7, 26)
                    line(39 + i * 7, 40, 39 + i * 7, 44)
                }
                rect(29, 13, 42, 42)
            } else if (root.slotIndex === 1 || root.slotIndex === 2) {
                circle(50, 34, 22)
                circle(50, 34, 14)
                circle(50, 34, 5)
                line(50, 12, 50, 19)
                line(50, 49, 50, 56)
                line(28, 34, 35, 34)
                line(65, 34, 72, 34)
                if (root.slotIndex === 1) {
                    line(45, 34, 49, 38)
                    line(49, 38, 57, 29)
                } else {
                    rect(39, 27, 23, 13)
                    circle(46, 32, 1.5)
                    circle(56, 36, 1.5)
                }
            } else if (root.slotIndex === 3) {
                rect(34, 24, 32, 24)
                line(50, 10, 50, 24)
                circle(50, 24, 3)
                circle(39, 36, 2.5)
                circle(61, 36, 2.5)
                rect(29, 19, 42, 34)
            } else if (root.slotIndex === 4) {
                ctx.beginPath()
                ctx.moveTo(50, 14)
                ctx.lineTo(72, 25)
                ctx.lineTo(50, 36)
                ctx.lineTo(28, 25)
                ctx.closePath()
                ctx.stroke()
                line(28, 25, 28, 46)
                line(28, 46, 50, 57)
                line(50, 57, 72, 46)
                line(72, 46, 72, 25)
                line(50, 36, 50, 57)
            } else {
                rect(32, 16, 36, 36)
                rect(37, 21, 12, 12)
                rect(51, 21, 12, 12)
                rect(37, 35, 12, 12)
                rect(51, 35, 12, 12)
                circle(50, 34, 7)
                line(43, 34, 57, 34)
                line(50, 27, 50, 41)
            }

            if (root.state === "RUNNING") {
                ctx.strokeStyle = "rgba(37,99,235,0.9)"
                ctx.lineWidth = 1.5
                line(8, 6 + root.scanPosition * 58, 92, 6 + root.scanPosition * 58)
            }
            ctx.restore()
        }
    }

    Rectangle {
        width: 6
        height: 6
        radius: 3
        x: 7
        y: 7
        color: root.state === "WAIT" ? "transparent" : root.accentColor
        visible: root.state !== "WAIT"

        SequentialAnimation on opacity {
            running: root.state === "RUNNING" || root.state === "NG"
            loops: Animation.Infinite
            NumberAnimation { to: 0.25; duration: 500 }
            NumberAnimation { to: 1; duration: 500 }
        }
    }

    NumberAnimation on scanPosition {
        running: root.state === "RUNNING"
        from: 0
        to: 1
        duration: 1800
        loops: Animation.Infinite
        easing.type: Easing.InOutSine
    }
}
