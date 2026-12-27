pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Freesbee.UI
import Freesbee.Media

Item {
    id: root

    required property MediaController controller
    property bool isFullScreen: false

    signal toggleFullScreenRequested()
    signal exitFullScreenRequested()
    signal quitRequested()
    signal aboutRequested()

    readonly property color greenPillBg: Theme.dark ? Qt.rgba(52 / 255, 211 / 255, 153 / 255, 0.16) : Theme.successSubtle
    readonly property color greenPillFg: Theme.dark ? "#6EE7B7" : "#047857"
    readonly property color cyanPillBg: Theme.dark ? Qt.rgba(56 / 255, 189 / 255, 248 / 255, 0.16) : Theme.infoSubtle
    readonly property color cyanPillFg: Theme.dark ? "#7DD3FC" : "#0369A1"

    readonly property var windowMenus: [
        {
            label: qsTr("File"),
            items: [
                {
                    label: qsTr("Open File…"),
                    shortcut: "Ctrl+O",
                    action: function() { mediaChooser.openFile(qsTr("Open Media File"), "") }
                },
                {
                    label: qsTr("Load Subtitle…"),
                    enabled: root.controller.isVideo,
                    action: function() { subtitleChooser.openFile(qsTr("Load Subtitle File"), "") }
                },
                {
                    label: qsTr("Close"),
                    enabled: root.controller.hasMedia,
                    action: function() { root.controller.closeMedia() }
                },
                { separator: true },
                {
                    label: qsTr("Quit"),
                    shortcut: "Ctrl+Q",
                    action: function() { root.quitRequested() }
                }
            ]
        },
        {
            label: qsTr("Playback"),
            items: [
                {
                    label: root.controller.playing ? qsTr("Pause") : qsTr("Play"),
                    shortcut: "Space",
                    enabled: root.controller.hasMedia,
                    action: function() { root.controller.togglePlayPause() }
                },
                {
                    label: qsTr("Previous in Folder"),
                    shortcut: "[",
                    enabled: root.controller.hasPrev,
                    action: function() { root.controller.prevFile() }
                },
                {
                    label: qsTr("Next in Folder"),
                    shortcut: "]",
                    enabled: root.controller.hasNext,
                    action: function() { root.controller.nextFile() }
                },
                { separator: true },
                {
                    label: qsTr("Speed (%1×)").arg(root.controller.playbackRate.toFixed(2).replace(/\.?0+$/, "")),
                    enabled: root.controller.hasMedia,
                    action: function() { root.controller.cycleSpeed() }
                },
                {
                    label: root.controller.repeatEnabled ? qsTr("Repeat: On") : qsTr("Repeat: Off"),
                    enabled: root.controller.hasMedia,
                    action: function() { root.controller.toggleRepeat() }
                },
                {
                    label: qsTr("Audio Track: %1").arg(root.controller.activeAudioLabel),
                    enabled: root.controller.hasMedia && root.controller.audioTracks.length > 1,
                    action: function() { root.controller.cycleAudioTrack() }
                },
                {
                    label: qsTr("Subtitles: %1").arg(root.controller.activeSubtitleLabel),
                    enabled: root.controller.isVideo && root.controller.subtitleTracks.length > 1,
                    action: function() { root.controller.cycleSubtitleTrack() }
                }
            ]
        },
        {
            label: qsTr("View"),
            items: [
                {
                    label: root.isFullScreen ? qsTr("Exit Full Screen") : qsTr("Full Screen"),
                    shortcut: "F",
                    enabled: root.controller.isVideo,
                    action: function() { root.toggleFullScreenRequested() }
                },
                { separator: true },
                {
                    label: Theme.dark ? qsTr("Light Mode") : qsTr("Dark Mode"),
                    action: function() { Theme.dark = !Theme.dark }
                }
            ]
        },
        {
            label: qsTr("Help"),
            items: [
                {
                    label: qsTr("About Media"),
                    action: function() { root.aboutRequested() }
                }
            ]
        }
    ]

    // Keyboard shortcuts per player.md
    Shortcut { sequence: "Space"; onActivated: root.controller.togglePlayPause() }
    Shortcut { sequence: "Left"; onActivated: root.controller.seekRelativeMs(-5000) }
    Shortcut { sequence: "Right"; onActivated: root.controller.seekRelativeMs(5000) }
    Shortcut { sequence: "Shift+Left"; onActivated: root.controller.seekRelativeMs(-30000) }
    Shortcut { sequence: "Shift+Right"; onActivated: root.controller.seekRelativeMs(30000) }
    Shortcut { sequence: "Up"; onActivated: root.controller.adjustVolume(0.05) }
    Shortcut { sequence: "Down"; onActivated: root.controller.adjustVolume(-0.05) }
    Shortcut { sequence: "M"; onActivated: root.controller.toggleMute() }
    Shortcut {
        sequence: "F"
        onActivated: {
            if (root.controller.isVideo)
                root.toggleFullScreenRequested()
        }
    }
    Shortcut { sequence: "Escape"; onActivated: root.exitFullScreenRequested() }
    Shortcut { sequence: "["; onActivated: root.controller.prevFile() }
    Shortcut { sequence: "]"; onActivated: root.controller.nextFile() }
    Shortcut { sequence: "Ctrl+O"; onActivated: mediaChooser.openFile(qsTr("Open Media File"), "") }
    Shortcut { sequence: "Ctrl+Q"; onActivated: root.quitRequested() }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Status message banner
        Rectangle {
            visible: root.controller.statusMessage !== ""
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            color: Theme.panel

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 8
                spacing: 8

                Icon {
                    name: Icons.info
                    size: 14
                    color: Theme.primary
                }

                Text {
                    Layout.fillWidth: true
                    text: root.controller.statusMessage
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textXs
                    color: Theme.textPrimary
                }

                Button {
                    text: qsTr("Dismiss")
                    variant: Button.Variant.Ghost
                    size: Button.Size.Sm
                    onClicked: root.controller.clearStatusMessage()
                }
            }

            Divider {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
            }
        }

        // ---------------- Welcome / Dropzone View
        WelcomeView {
            visible: !root.controller.hasMedia
            Layout.fillWidth: true
            Layout.fillHeight: true
            controller: root.controller
            onOpenFileRequested: mediaChooser.openFile(qsTr("Open Media File"), "")
        }

        // ---------------- Active Video or Audio View
        ColumnLayout {
            visible: root.controller.hasMedia
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Top Video Header Bar (hidden in compact Audio mode)
            Rectangle {
                visible: root.controller.isVideo
                Layout.fillWidth: true
                Layout.preferredHeight: 46
                color: Theme.dark ? "#0D1520" : Theme.panel

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 14
                    spacing: 8

                    Text {
                        text: root.controller.fileName
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        Layout.maximumWidth: 300
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: Theme.textPrimary
                    }

                    Rectangle {
                        visible: root.controller.codecBadge !== ""
                        Layout.preferredWidth: codecLbl.implicitWidth + 14
                        Layout.preferredHeight: 20
                        radius: 5
                        color: Theme.surfaceVariant

                        Text {
                            id: codecLbl
                            anchors.centerIn: parent
                            text: root.controller.codecBadge
                            textFormat: Text.PlainText
                            font.family: Theme.fontFamilyMono
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            color: Theme.textSecondary
                        }
                    }

                    Rectangle {
                        visible: root.controller.folderPositionText !== ""
                        Layout.preferredWidth: posLbl.implicitWidth + 14
                        Layout.preferredHeight: 20
                        radius: 5
                        color: Theme.surfaceVariant

                        Text {
                            id: posLbl
                            anchors.centerIn: parent
                            text: root.controller.folderPositionText
                            textFormat: Text.PlainText
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            color: Theme.textSecondary
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Rectangle {
                        visible: root.controller.screenAwake
                        Layout.preferredWidth: awakeLbl.implicitWidth + 14
                        Layout.preferredHeight: 20
                        radius: 5
                        color: root.greenPillBg

                        Text {
                            id: awakeLbl
                            anchors.centerIn: parent
                            text: qsTr("Screen awake")
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            color: root.greenPillFg
                        }
                    }

                    Button {
                        text: qsTr("Open File…")
                        variant: Button.Variant.Neutral
                        size: Button.Size.Sm
                        onClicked: mediaChooser.openFile(qsTr("Open Media File"), "")
                    }
                }

                Divider {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                }
            }

            // Video Canvas OR Compact Audio Card
            VideoCanvas {
                visible: root.controller.isVideo
                Layout.fillWidth: true
                Layout.fillHeight: true
                controller: root.controller
            }

            AudioCard {
                visible: root.controller.isAudio
                Layout.fillWidth: true
                Layout.fillHeight: true
                controller: root.controller
            }

            // Bottom Playback Dock
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: root.controller.isAudio ? 108 : 92
                color: Theme.panel

                Divider {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 18
                    anchors.rightMargin: 18
                    anchors.topMargin: 12
                    anchors.bottomMargin: 12
                    spacing: root.controller.isAudio ? 8 : 10

                    // Interactive seek track
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Item {
                            id: seekTrack
                            Layout.fillWidth: true
                            Layout.preferredHeight: 16

                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width
                                height: 6
                                radius: 3
                                color: Theme.surfaceVariant

                                Rectangle {
                                    width: Math.max(0, Math.min(parent.width, parent.width * root.controller.progress))
                                    height: parent.height
                                    radius: 3
                                    color: Theme.primary
                                }
                            }

                            Rectangle {
                                x: Math.max(0, Math.min(seekTrack.width - width, seekTrack.width * root.controller.progress - width / 2))
                                anchors.verticalCenter: parent.verticalCenter
                                width: 14
                                height: 14
                                radius: 7
                                color: Theme.primary
                                border.color: Theme.panel
                                border.width: 2
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                function seekAt(mouseX: real): void {
                                    if (root.controller.durationMs <= 0)
                                        return
                                    const frac = Math.max(0, Math.min(1, mouseX / seekTrack.width))
                                    root.controller.seekMs(Math.round(frac * root.controller.durationMs))
                                }
                                onPressed: (mouse) => seekAt(mouse.x)
                                onPositionChanged: (mouse) => {
                                    if (pressed)
                                        seekAt(mouse.x)
                                }
                            }
                        }

                        // Compact audio timestamps directly under seek track
                        RowLayout {
                            visible: root.controller.isAudio
                            Layout.fillWidth: true

                            Text {
                                text: root.controller.positionText
                                textFormat: Text.PlainText
                                font.family: Theme.fontFamilyMono
                                font.pixelSize: 11
                                color: Theme.textSecondary
                            }

                            Item { Layout.fillWidth: true }

                            Text {
                                text: root.controller.durationText
                                textFormat: Text.PlainText
                                font.family: Theme.fontFamilyMono
                                font.pixelSize: 11
                                color: Theme.textDisabled
                            }
                        }
                    }

                    // Transport + Track & Volume Row
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        // Prev
                        Rectangle {
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 32
                            radius: Theme.radiusSm
                            color: prevHover.hovered && root.controller.hasPrev ? Theme.hover : Theme.surface
                            border.color: Theme.border
                            border.width: 1
                            opacity: root.controller.hasPrev ? 1.0 : 0.45

                            Icon {
                                anchors.centerIn: parent
                                name: Icons.skipBack
                                size: 14
                                color: Theme.textPrimary
                            }

                            HoverHandler { id: prevHover; cursorShape: root.controller.hasPrev ? Qt.PointingHandCursor : Qt.ArrowCursor }
                            MouseArea {
                                anchors.fill: parent
                                enabled: root.controller.hasPrev
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.controller.prevFile()
                            }
                        }

                        // Play / Pause circle
                        Rectangle {
                            Layout.preferredWidth: 38
                            Layout.preferredHeight: 38
                            radius: 19
                            color: Theme.primary

                            Icon {
                                anchors.centerIn: parent
                                name: root.controller.playing ? Icons.pause : Icons.play
                                size: 17
                                color: Theme.dark ? "#0F1722" : "#FFFFFF"
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.controller.togglePlayPause()
                            }
                        }

                        // Next
                        Rectangle {
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 32
                            radius: Theme.radiusSm
                            color: nextHover.hovered && root.controller.hasNext ? Theme.hover : Theme.surface
                            border.color: Theme.border
                            border.width: 1
                            opacity: root.controller.hasNext ? 1.0 : 0.45

                            Icon {
                                anchors.centerIn: parent
                                name: Icons.skipForward
                                size: 14
                                color: Theme.textPrimary
                            }

                            HoverHandler { id: nextHover; cursorShape: root.controller.hasNext ? Qt.PointingHandCursor : Qt.ArrowCursor }
                            MouseArea {
                                anchors.fill: parent
                                enabled: root.controller.hasNext
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.controller.nextFile()
                            }
                        }

                        // Video elapsed / total time
                        Row {
                            visible: root.controller.isVideo
                            Layout.leftMargin: 6
                            spacing: 4

                            Text {
                                text: root.controller.positionText
                                textFormat: Text.PlainText
                                font.family: Theme.fontFamilyMono
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                color: Theme.textPrimary
                            }
                            Text {
                                text: "/ " + root.controller.durationText
                                textFormat: Text.PlainText
                                font.family: Theme.fontFamilyMono
                                font.pixelSize: 12
                                color: Theme.textDisabled
                            }
                        }

                        Item {
                            visible: root.controller.isVideo
                            Layout.fillWidth: true
                        }

                        // Repeat pill
                        Rectangle {
                            Layout.preferredWidth: repLbl.implicitWidth + 16
                            Layout.preferredHeight: 26
                            radius: Theme.radiusSm
                            color: root.controller.repeatEnabled ? root.cyanPillBg : Theme.surface
                            border.color: root.controller.repeatEnabled ? root.cyanPillFg : Theme.border
                            border.width: 1

                            Text {
                                id: repLbl
                                anchors.centerIn: parent
                                text: qsTr("Repeat")
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                color: root.controller.repeatEnabled ? root.cyanPillFg : Theme.textSecondary
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.controller.toggleRepeat()
                            }
                        }

                        // Speed pill
                        Rectangle {
                            Layout.preferredWidth: spdLbl.implicitWidth + 16
                            Layout.preferredHeight: 26
                            radius: Theme.radiusSm
                            color: Math.abs(root.controller.playbackRate - 1.0) > 0.05 ? root.cyanPillBg : Theme.surface
                            border.color: Theme.border
                            border.width: 1

                            Text {
                                id: spdLbl
                                anchors.centerIn: parent
                                text: root.controller.playbackRate.toFixed(2).replace(/\.?0+$/, "") + "×"
                                font.family: Theme.fontFamilyMono
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                color: Math.abs(root.controller.playbackRate - 1.0) > 0.05 ? root.cyanPillFg : Theme.textPrimary
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.controller.cycleSpeed()
                            }
                        }

                        // Subtitles pill (video only)
                        Rectangle {
                            visible: root.controller.isVideo
                            Layout.preferredWidth: ccLbl.implicitWidth + 16
                            Layout.preferredHeight: 26
                            radius: Theme.radiusSm
                            color: root.controller.activeSubtitleTrack > 0 ? root.cyanPillBg : Theme.surface
                            border.color: root.controller.activeSubtitleTrack > 0 ? root.cyanPillFg : Theme.border
                            border.width: 1

                            Text {
                                id: ccLbl
                                anchors.centerIn: parent
                                text: qsTr("CC: %1").arg(root.controller.activeSubtitleLabel)
                                textFormat: Text.PlainText
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                color: root.controller.activeSubtitleTrack > 0 ? root.cyanPillFg : Theme.textSecondary
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.controller.cycleSubtitleTrack()
                            }
                        }

                        // Audio track pill (video only)
                        Rectangle {
                            visible: root.controller.isVideo
                            Layout.preferredWidth: audLbl.implicitWidth + 16
                            Layout.preferredHeight: 26
                            radius: Theme.radiusSm
                            color: Theme.surface
                            border.color: Theme.border
                            border.width: 1

                            Text {
                                id: audLbl
                                anchors.centerIn: parent
                                text: qsTr("Audio: %1").arg(root.controller.activeAudioLabel)
                                textFormat: Text.PlainText
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                color: Theme.textPrimary
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.controller.cycleAudioTrack()
                            }
                        }

                        Item {
                            visible: root.controller.isAudio
                            Layout.fillWidth: true
                        }

                        // Volume mute icon + bar
                        RowLayout {
                            spacing: 6

                            Icon {
                                name: root.controller.muted || root.controller.volume <= 0.01
                                    ? Icons.speakerSlash
                                    : Icons.speakerHigh
                                size: 15
                                color: Theme.textSecondary

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.controller.toggleMute()
                                }
                            }

                            Item {
                                id: volTrack
                                Layout.preferredWidth: 78
                                Layout.preferredHeight: 16

                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width
                                    height: 4
                                    radius: 2
                                    color: Theme.surfaceVariant

                                    Rectangle {
                                        width: parent.width * (root.controller.muted ? 0 : root.controller.volume)
                                        height: parent.height
                                        radius: 2
                                        color: root.cyanPillFg
                                    }
                                }

                                Rectangle {
                                    x: Math.max(0, Math.min(volTrack.width - width,
                                        volTrack.width * (root.controller.muted ? 0 : root.controller.volume) - width / 2))
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 10
                                    height: 10
                                    radius: 5
                                    color: root.cyanPillFg
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    function setVol(mouseX: real): void {
                                        root.controller.volume = mouseX / volTrack.width
                                    }
                                    onPressed: (mouse) => setVol(mouse.x)
                                    onPositionChanged: (mouse) => {
                                        if (pressed)
                                            setVol(mouse.x)
                                    }
                                }
                            }
                        }

                        // Fullscreen button (video only)
                        Rectangle {
                            visible: root.controller.isVideo
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 28
                            radius: Theme.radiusSm
                            color: fsHover.hovered ? Theme.hover : Theme.surface
                            border.color: Theme.border
                            border.width: 1

                            Icon {
                                anchors.centerIn: parent
                                name: root.isFullScreen ? Icons.arrowsIn : Icons.arrowsOut
                                size: 14
                                color: Theme.textPrimary
                            }

                            HoverHandler { id: fsHover; cursorShape: Qt.PointingHandCursor }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.toggleFullScreenRequested()
                            }
                        }
                    }
                }
            }
        }
    }

    // Drag-and-drop overlay
    DropArea {
        id: dropArea
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: (drop) => {
            if (drop.hasUrls && drop.urls.length > 0)
                root.controller.openFile(String(drop.urls[0]))
        }
    }

    Rectangle {
        visible: dropArea.containsDrag
        anchors.fill: parent
        color: Qt.rgba(15 / 255, 23 / 255, 34 / 255, 0.72)
        border.color: Theme.primary
        border.width: 3

        Text {
            anchors.centerIn: parent
            text: qsTr("Drop to play")
            font.family: Theme.fontFamily
            font.pixelSize: 20
            font.weight: Font.Bold
            color: Theme.primary
        }
    }

    // File Choosers
    FileChooser {
        id: mediaChooser
        onAccepted: (path) => root.controller.openFile(path)
    }

    FileChooser {
        id: subtitleChooser
        onAccepted: (path) => root.controller.openSubtitleFile(path)
    }
}
