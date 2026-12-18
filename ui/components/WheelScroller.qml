import QtQuick

WheelHandler {
    id: handler
    required property Flickable flickable
    property real step: 110
    target: null
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    orientation: Qt.Vertical

    function clamp(y) {
        const top = flickable.originY
        const bottom = flickable.originY + Math.max(0, flickable.contentHeight - flickable.height)
        return Math.max(top, Math.min(bottom, y))
    }

    onWheel: (event) => {
        if (event.angleDelta.y === 0 && event.pixelDelta.y === 0) {
            event.accepted = false
            return
        }
        flickable.cancelFlick()
        if (event.pixelDelta.y !== 0 && event.device.type === PointerDevice.TouchPad) {
            animation.stop()
            flickable.contentY = clamp(flickable.contentY - event.pixelDelta.y)
        } else {
            const base = animation.running ? animation.to : flickable.contentY
            const target = clamp(base - event.angleDelta.y / 120 * step)
            animation.stop()
            animation.from = flickable.contentY
            animation.to = target
            animation.start()
        }
        event.accepted = true
    }

    property NumberAnimation animation: NumberAnimation {
        target: handler.flickable
        property: "contentY"
        duration: 140
        easing.type: Easing.OutCubic
    }
}
