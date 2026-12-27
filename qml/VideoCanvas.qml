pragma ComponentBehavior: Bound
import QtQuick
import Freesbee.UI
import Freesbee.Media

Rectangle {
    id: root

    required property MediaController controller

    property Item activeEngineItem: null

    color: "#070B11"
    clip: true

    Component.onCompleted: {
        if (root.controller.usesMpv) {
            const mpvItem = Qt.createQmlObject(
                'import QtQuick; import Freesbee.Media; MpvVideoItem { anchors.fill: parent }',
                engineHost,
                "DynamicMpvVideoItem"
            )
            if (mpvItem) {
                root.activeEngineItem = mpvItem
                root.controller.attachEngineItem(mpvItem)
            }
        } else if (root.controller.usesQtMultimedia) {
            const vo = Qt.createQmlObject(
                'import QtQuick; import QtMultimedia; VideoOutput { anchors.fill: parent; fillMode: VideoOutput.PreserveAspectFit }',
                engineHost,
                "DynamicQtVideoOutput"
            )
            if (vo) {
                root.activeEngineItem = vo
                root.controller.attachEngineItem(vo)
            }
        }
    }

    Item {
        id: engineHost
        anchors.fill: parent
        visible: !root.controller.demoMode
    }

    // Stylized cinema preview frame in --demo mode
    Canvas {
        id: demoCanvas
        anchors.fill: parent
        visible: root.controller.demoMode

        onPaint: {
            const ctx = getContext("2d")
            const w = width
            const h = height
            const sky = ctx.createLinearGradient(0, 0, 0, h)
            sky.addColorStop(0.0, "#1C3858")
            sky.addColorStop(0.55, "#112238")
            sky.addColorStop(1.0, "#09111C")
            ctx.fillStyle = sky
            ctx.fillRect(0, 0, w, h)

            // Soft moon glow
            const mx = w * 0.73
            const my = h * 0.28
            ctx.beginPath()
            ctx.arc(mx, my, 42, 0, Math.PI * 2)
            ctx.fillStyle = "rgba(245, 200, 90, 0.24)"
            ctx.fill()

            ctx.beginPath()
            ctx.arc(mx, my, 24, 0, Math.PI * 2)
            ctx.fillStyle = "rgba(250, 224, 150, 0.85)"
            ctx.fill()

            // Far hills
            ctx.beginPath()
            ctx.moveTo(0, h * 0.76)
            ctx.lineTo(w * 0.20, h * 0.56)
            ctx.lineTo(w * 0.44, h * 0.68)
            ctx.lineTo(w * 0.68, h * 0.52)
            ctx.lineTo(w, h * 0.66)
            ctx.lineTo(w, h)
            ctx.lineTo(0, h)
            ctx.closePath()
            ctx.fillStyle = "#0B131E"
            ctx.fill()

            // Near ridge
            ctx.beginPath()
            ctx.moveTo(0, h * 0.84)
            ctx.lineTo(w * 0.28, h * 0.72)
            ctx.lineTo(w * 0.56, h * 0.81)
            ctx.lineTo(w * 0.85, h * 0.70)
            ctx.lineTo(w, h * 0.78)
            ctx.lineTo(w, h)
            ctx.lineTo(0, h)
            ctx.closePath()
            ctx.fillStyle = "#070C14"
            ctx.fill()
        }

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
    }

    // Click to toggle play/pause; double-click handled by parent
    MouseArea {
        anchors.fill: parent
        onClicked: root.controller.togglePlayPause()
    }

    // Centered plain-text subtitle caption overlay
    Rectangle {
        visible: root.controller.activeSubtitleText !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 22
        width: Math.min(parent.width - 48, subText.implicitWidth + 28)
        height: subText.implicitHeight + 14
        radius: 6
        color: Qt.rgba(7 / 255, 11 / 255, 17 / 255, 0.78)

        Text {
            id: subText
            anchors.centerIn: parent
            width: Math.min(root.width - 76, implicitWidth)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: root.controller.activeSubtitleText
            textFormat: Text.PlainText
            font.family: Theme.fontFamily
            font.pixelSize: 17
            font.weight: Font.DemiBold
            color: "#F8FAFC"
        }
    }
}
