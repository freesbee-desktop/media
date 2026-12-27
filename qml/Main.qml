pragma ComponentBehavior: Bound
import QtQuick
import Freesbee.UI
import Freesbee.Media

FreesbeeWindow {
    id: win

    required property MediaController controller

    readonly property bool isFullScreen: win.visibility === Window.FullScreen

    width: controller.isAudio ? 560 : 960
    height: controller.isAudio ? 380 : 600
    minimumWidth: controller.isAudio ? 480 : 680
    minimumHeight: controller.isAudio ? 340 : 440
    visible: true
    title: controller.hasMedia ? controller.fileName : qsTr("Media")
    appName: qsTr("Media")
    helpPage: "media"

    Component.onCompleted: {
        if (win.controller.startDark)
            Theme.dark = true
    }

    Connections {
        target: win.controller
        function onMediaChanged(): void {
            if (win.isFullScreen)
                return
            if (win.controller.isAudio) {
                win.width = 560
                win.height = 380
            } else if (win.width < 800 || win.height < 520) {
                win.width = 960
                win.height = 600
            }
        }
    }

    MediaView {
        id: view
        anchors.fill: parent
        controller: win.controller
        isFullScreen: win.isFullScreen
        onToggleFullScreenRequested: {
            if (win.isFullScreen)
                win.showNormal()
            else
                win.showFullScreen()
        }
        onExitFullScreenRequested: {
            if (win.isFullScreen)
                win.showNormal()
        }
        onQuitRequested: Qt.quit()
        onAboutRequested: aboutDialog.open()
    }

    menus: view.windowMenus

    AboutDialog {
        id: aboutDialog
        controller: win.controller
    }
}
