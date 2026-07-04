import QtQuick 2.15
import QtQuick.Window 2.15
import "pages"
import "components"

Window {
    id: root

    width: 1440
    height: 900
    minimumWidth: 1180
    minimumHeight: 760
    visible: true
    title: "Sentinel Industrial Monitor"
    color: "#F5F5F7"

    property string page: "overview"
    property int selectedSlot: 0
    property string selectedTitle: "通道 01"
    property string selectedStatus: "empty"
    property string selectedDetail: ""
    property int selectedRevision: 0
    property bool selectedConnected: false

    ListModel {
        id: slotModel
        ListElement { slotNo: "01"; title: "通道 01 - 空置"; status: "empty"; detail: "等待相机接入..."; connected: false; revision: 0; url: "" }
        ListElement { slotNo: "02"; title: "通道 02 - 空置"; status: "empty"; detail: "等待相机接入..."; connected: false; revision: 0; url: "" }
        ListElement { slotNo: "03"; title: "通道 03 - 空置"; status: "empty"; detail: "等待相机接入..."; connected: false; revision: 0; url: "" }
        ListElement { slotNo: "04"; title: "通道 04 - 空置"; status: "empty"; detail: "等待相机接入..."; connected: false; revision: 0; url: "" }
        ListElement { slotNo: "05"; title: "通道 05 - 空置"; status: "empty"; detail: "等待相机接入..."; connected: false; revision: 0; url: "" }
        ListElement { slotNo: "06"; title: "通道 06 - 空置"; status: "empty"; detail: "等待相机接入..."; connected: false; revision: 0; url: "" }
        ListElement { slotNo: "07"; title: "通道 07 - 空置"; status: "empty"; detail: "等待相机接入..."; connected: false; revision: 0; url: "" }
        ListElement { slotNo: "08"; title: "通道 08 - 空置"; status: "empty"; detail: "等待相机接入..."; connected: false; revision: 0; url: "" }
    }

    ListModel {
        id: logModel
        ListElement { timeText: "00:00:00"; typeText: "SYSTEM"; messageText: "UI ready. Eight camera slots are available." }
        ListElement { timeText: "00:00:00"; typeText: "CAMERA"; messageText: "Default RTSP parameters: 192.168.1.10:554 / admin / main / TCP." }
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

    function updateSelectedFromModel() {
        if (selectedSlot < 0 || selectedSlot >= slotModel.count) {
            return
        }
        var item = slotModel.get(selectedSlot)
        selectedTitle = item.title
        selectedStatus = item.status
        selectedDetail = item.detail
        selectedRevision = item.revision
        selectedConnected = item.connected
    }

    function resetSlot(index) {
        var slotNo = ("0" + (index + 1)).slice(-2)
        slotModel.setProperty(index, "title", "通道 " + slotNo + " - 空置")
        slotModel.setProperty(index, "status", "empty")
        slotModel.setProperty(index, "detail", "等待相机接入...")
        slotModel.setProperty(index, "connected", false)
        slotModel.setProperty(index, "url", "")
        slotModel.setProperty(index, "revision", slotModel.get(index).revision + 1)
    }

    OverviewPage {
        id: overviewPage
        anchors.fill: parent
        visible: root.page === "overview"
        slotModel: slotModel
        logModel: logModel
        controller: cameraController
        selectedSlot: root.selectedSlot

        onAddRequested: function(slotIndex) {
            root.selectedSlot = slotIndex
            cameraDialog.openForSlot(slotIndex)
        }

        onReleaseRequested: function(slotIndex) {
            cameraController.closeSlot(slotIndex)
        }

        onOpenRequested: function(slotIndex) {
            root.selectedSlot = slotIndex
            root.updateSelectedFromModel()
            root.page = "detail"
        }

        onClearLogsRequested: logModel.clear()
    }

    MonitorDetailPage {
        id: detailPage
        anchors.fill: parent
        visible: root.page === "detail"
        slotIndex: root.selectedSlot
        title: root.selectedTitle
        status: root.selectedStatus
        detail: root.selectedDetail
        revision: root.selectedRevision
        connected: root.selectedConnected
        logModel: logModel
        controller: cameraController

        onBackRequested: root.page = "overview"
        onReleaseRequested: function(slotIndex) {
            cameraController.closeSlot(slotIndex)
            root.page = "overview"
        }
    }

    CameraConfigDialog {
        id: cameraDialog
        visible: false

        onAccepted: function(slotIndex, config) {
            root.selectedSlot = slotIndex
            slotModel.setProperty(slotIndex, "title", "通道 " + ("0" + (slotIndex + 1)).slice(-2) + " - " + config.cameraName)
            slotModel.setProperty(slotIndex, "status", "connecting")
            slotModel.setProperty(slotIndex, "detail", "正在连接 " + config.ip + ":" + config.rtspPort)
            slotModel.setProperty(slotIndex, "connected", false)
            addLog("CAMERA", "Open slot " + (slotIndex + 1) + " with " + config.ip + ":" + config.rtspPort + ".")
            var ok = cameraController.openSlot(slotIndex, config)
            addLog(ok ? "CAMERA" : "ERROR", "cameraController.openSlot returned " + ok)
        }
    }

    Connections {
        target: cameraController

        function onFrameChanged(slotIndex, revision) {
            slotModel.setProperty(slotIndex, "revision", revision)
            if (cameraController.hasFrame(slotIndex)) {
                slotModel.setProperty(slotIndex, "connected", true)
                slotModel.setProperty(slotIndex, "status", "online")
                slotModel.setProperty(slotIndex, "detail", "实时预览 640x360 / 主码流 / TCP")
            }
            if (root.selectedSlot === slotIndex) {
                root.updateSelectedFromModel()
            }
        }

        function onSlotStatusChanged(slotIndex, status, detail) {
            slotModel.setProperty(slotIndex, "status", status)
            slotModel.setProperty(slotIndex, "detail", detail)
            if (status === "error") {
                slotModel.setProperty(slotIndex, "connected", false)
                addLog("ERROR", "Slot " + (slotIndex + 1) + ": " + detail)
            } else {
                addLog("CAMERA", "Slot " + (slotIndex + 1) + ": " + detail)
            }
            if (root.selectedSlot === slotIndex) {
                root.updateSelectedFromModel()
            }
        }

        function onSlotOpened(slotIndex, cameraName, url) {
            slotModel.setProperty(slotIndex, "url", url)
            slotModel.setProperty(slotIndex, "title", "通道 " + ("0" + (slotIndex + 1)).slice(-2) + " - " + cameraName)
            addLog("CAMERA", "RTSP URL: " + url)
            if (root.selectedSlot === slotIndex) {
                root.updateSelectedFromModel()
            }
        }

        function onSlotClosed(slotIndex) {
            root.resetSlot(slotIndex)
            addLog("CAMERA", "Slot " + (slotIndex + 1) + " released.")
            if (root.selectedSlot === slotIndex) {
                root.updateSelectedFromModel()
            }
        }

        function onLogMessage(type, message) {
            addLog(type, message)
        }
    }
}
