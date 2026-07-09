import QtQuick 2.15
import QtQuick.Window 2.15
import "components"
import "pages"

Window {
    id: root

    width: 1440
    height: 900
    minimumWidth: 1180
    minimumHeight: 760
    visible: true
    title: "Sentinel Industrial Inspection Monitor"
    color: "#F9F9FF"

    property int slotIndex: 0
    property string cameraTitle: "Channel 01"
    property string cameraStatus: "empty"
    property string cameraDetail: "Double-click the display area to add a camera."
    property int cameraRevision: 0
    property bool cameraConnected: false

    ListModel {
        id: logModel
        ListElement { timeText: "00:00:00"; typeText: "SYSTEM"; messageText: "Monitor detail page is ready." }
        ListElement { timeText: "00:00:00"; typeText: "CAMERA"; messageText: "Double-click the empty display area to add a camera." }
    }

    ListModel {
        id: checkpointModel
        ListElement { slotNo: "01"; name: "外观完整性检测"; result: "PASS"; cost: "0.8s"; snapshotReady: false; snapshotRevision: 0 }
        ListElement { slotNo: "02"; name: "清理区域/清洁度检测"; result: "PASS"; cost: "0.9s"; snapshotReady: false; snapshotRevision: 0 }
        ListElement { slotNo: "03"; name: "清理区域/清洁度检测"; result: "NG"; cost: "1.2s"; snapshotReady: false; snapshotRevision: 0 }
        ListElement { slotNo: "04"; name: "抓取物料及定位"; result: "RUNNING"; cost: "3.1s"; snapshotReady: false; snapshotRevision: 0 }
        ListElement { slotNo: "05"; name: "包装防护性检测"; result: "WAIT"; cost: "-"; snapshotReady: false; snapshotRevision: 0 }
        ListElement { slotNo: "06"; name: "成品最终落位检测"; result: "WAIT"; cost: "-"; snapshotReady: false; snapshotRevision: 0 }
    }

    function nowText() {
        var date = new Date()
        return ("0" + date.getHours()).slice(-2) + ":" +
               ("0" + date.getMinutes()).slice(-2) + ":" +
               ("0" + date.getSeconds()).slice(-2)
    }

    function addLog(typeText, messageText) {
        logModel.insert(0, {
            "timeText": nowText(),
            "typeText": typeText,
            "messageText": messageText
        })
        while (logModel.count > 120) {
            logModel.remove(logModel.count - 1)
        }
    }

    function resetCheckpointSnapshots() {
        for (var i = 0; i < checkpointModel.count; ++i) {
            checkpointModel.setProperty(i, "snapshotReady", false)
            checkpointModel.setProperty(i, "snapshotRevision", 0)
        }
    }

    function updateCheckpointSnapshots(slotIndex) {
        if (!cameraController.hasFrame(slotIndex)) {
            return
        }

        for (var i = 0; i < checkpointModel.count; ++i) {
            var item = checkpointModel.get(i)
            if (item.snapshotReady || item.result === "WAIT") {
                continue
            }

            var snapshotRevision = cameraController.captureSnapshot(slotIndex, i)
            if (snapshotRevision > 0) {
                checkpointModel.setProperty(i, "snapshotReady", true)
                checkpointModel.setProperty(i, "snapshotRevision", snapshotRevision)
                addLog("AI", "Checkpoint Slot " + item.slotNo + " captured: " + item.name)
            }
        }
    }

    MonitorDetailPage {
        id: detailPage
        anchors.fill: parent
        slotIndex: root.slotIndex
        title: root.cameraTitle
        status: root.cameraStatus
        detail: root.cameraDetail
        revision: root.cameraRevision
        connected: root.cameraConnected
        logModel: logModel
        checkpointModel: checkpointModel
        controller: cameraController
        showBackButton: false

        onAddCameraRequested: function(slotIndex) {
            root.slotIndex = slotIndex
            cameraDialog.openForSlot(slotIndex)
        }

        onReleaseRequested: function(slotIndex) {
            cameraController.closeSlot(slotIndex)
        }

        onMqttTestRequested: function(message) {
            addLog("MQTT", "Test detect/request requested: " + message)
            mqttStationClient.publishTestDetectRequest(message)
        }
    }

    CameraConfigDialog {
        id: cameraDialog

        onAccepted: function(slotIndex, config) {
            root.slotIndex = slotIndex
            resetCheckpointSnapshots()
            root.cameraTitle = "Channel " + ("0" + (slotIndex + 1)).slice(-2) + " - " + config.cameraName
            root.cameraStatus = "connecting"
            root.cameraDetail = "Connecting to " + config.ip + ":" + config.rtspPort
            root.cameraConnected = false
            addLog("CAMERA", "Open slot " + (slotIndex + 1) + " with " + config.ip + ":" + config.rtspPort + ".")

            var ok = cameraController.openSlot(slotIndex, config)
            if (!ok) {
                root.cameraStatus = "error"
                root.cameraDetail = "Open failed."
            }
            addLog(ok ? "CAMERA" : "ERROR", "cameraController.openSlot returned " + ok)
        }

        onCancelled: {
            addLog("CAMERA", "Camera dialog cancelled.")
        }
    }

    Connections {
        target: cameraController

        function onFrameChanged(slotIndex, revision) {
            if (root.slotIndex !== slotIndex) {
                return
            }
            root.cameraRevision = revision
            if (cameraController.hasFrame(slotIndex)) {
                root.cameraConnected = true
                root.cameraStatus = "online"
                root.cameraDetail = "Live preview is available."
                updateCheckpointSnapshots(slotIndex)
            }
        }

        function onSlotStatusChanged(slotIndex, status, detail) {
            if (root.slotIndex !== slotIndex) {
                return
            }
            root.cameraStatus = status
            root.cameraDetail = detail
            if (status === "error") {
                root.cameraConnected = false
            }
            addLog(status === "error" ? "ERROR" : "CAMERA", "Slot " + (slotIndex + 1) + ": " + detail)
        }

        function onSlotOpened(slotIndex, cameraName, url) {
            if (root.slotIndex !== slotIndex) {
                return
            }
            root.cameraTitle = "Channel " + ("0" + (slotIndex + 1)).slice(-2) + " - " + cameraName
            addLog("CAMERA", "RTSP URL: " + url)
        }

        function onSlotClosed(slotIndex) {
            if (root.slotIndex !== slotIndex) {
                return
            }
            root.cameraStatus = "empty"
            root.cameraDetail = "Double-click the display area to add a camera."
            root.cameraConnected = false
            root.cameraRevision = root.cameraRevision + 1
            resetCheckpointSnapshots()
            addLog("CAMERA", "Slot " + (slotIndex + 1) + " released.")
        }

        function onLogMessage(type, message) {
            addLog(type, message)
        }
    }

    Connections {
        target: mqttStationClient

        function onLogMessage(type, message) {
            addLog(type, message)
        }
    }
}
