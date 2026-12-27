pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Freesbee.UI
import Freesbee.Media

Flickable {
    id: root

    required property MediaController controller
    signal openFileRequested()

    readonly property color greenPillBg: Theme.dark ? Qt.rgba(52 / 255, 211 / 255, 153 / 255, 0.16) : Theme.successSubtle
    readonly property color greenPillFg: Theme.dark ? "#6EE7B7" : "#047857"
    readonly property color cyanPillBg: Theme.dark ? Qt.rgba(56 / 255, 189 / 255, 248 / 255, 0.16) : Theme.infoSubtle
    readonly property color cyanPillFg: Theme.dark ? "#7DD3FC" : "#0369A1"

    clip: true
    contentWidth: width
    contentHeight: Math.max(height, col.implicitHeight + 56)
    boundsBehavior: Flickable.StopAtBounds

    ColumnLayout {
        id: col
        anchors.horizontalCenter: parent.horizontalCenter
        y: 28
        width: Math.min(root.width - 64, 720)
        spacing: 18

        // Dropzone card
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 236
            radius: Theme.radiusLg
            color: Theme.surface
            border.color: Theme.border
            border.width: 1

            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width - 48
                spacing: 10

                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 64
                    Layout.preferredHeight: 64
                    radius: 32
                    color: "#14283D"
                    border.color: Theme.border
                    border.width: 1

                    Icon {
                        anchors.centerIn: parent
                        name: Icons.play
                        size: 26
                        color: "#F5C400"
                    }
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Drop a video or audio file to play")
                    font.family: Theme.fontFamily
                    font.pixelSize: 19
                    font.weight: Font.DemiBold
                    color: Theme.textPrimary
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("Supports MP4, MKV, WebM, FLAC, MP3, Ogg, Opus and external .srt subtitles.")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.textSm
                    color: Theme.textSecondary
                }

                Item { Layout.preferredHeight: 4 }

                Button {
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Open File…")
                    iconName: Icons.folderOpen
                    variant: Button.Variant.Filled
                    size: Button.Size.Md
                    onClicked: root.openFileRequested()
                }
            }
        }

        // Recent Files card
        Rectangle {
            visible: root.controller.recentFiles.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: recentCol.implicitHeight + 28
            radius: Theme.radiusLg
            color: Theme.surface
            border.color: Theme.border
            border.width: 1

            ColumnLayout {
                id: recentCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 14
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 8

                    Text {
                        text: qsTr("Recent Files")
                        font.family: Theme.fontFamily
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        color: Theme.textPrimary
                    }

                    Item { Layout.fillWidth: true }

                    Button {
                        text: qsTr("Clear Recent")
                        variant: Button.Variant.Ghost
                        size: Button.Size.Sm
                        onClicked: root.controller.clearRecent()
                    }
                }

                Repeater {
                    model: root.controller.recentFiles

                    delegate: ColumnLayout {
                        id: recRow
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 0

                        Divider { Layout.fillWidth: true }

                        Item {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 54

                            Rectangle {
                                anchors.fill: parent
                                anchors.topMargin: 2
                                anchors.bottomMargin: 2
                                radius: Theme.radiusSm
                                color: recHover.hovered ? Theme.hover : "transparent"
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 6
                                spacing: 12

                                Rectangle {
                                    Layout.minimumWidth: 52
                                    Layout.preferredWidth: 52
                                    Layout.maximumWidth: 52
                                    Layout.preferredHeight: 20
                                    radius: 5
                                    color: Boolean(recRow.modelData.isVideo) ? root.cyanPillBg : root.greenPillBg

                                    Text {
                                        anchors.centerIn: parent
                                        text: String(recRow.modelData.kindBadge)
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                        font.weight: Font.DemiBold
                                        color: Boolean(recRow.modelData.isVideo) ? root.cyanPillFg : root.greenPillFg
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Text {
                                        Layout.fillWidth: true
                                        text: String(recRow.modelData.fileName)
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                        color: Theme.textPrimary
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: String(recRow.modelData.folderDisplay)
                                        textFormat: Text.PlainText
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 11
                                        color: Theme.textDisabled
                                    }
                                }

                                Text {
                                    text: String(recRow.modelData.positionSummary)
                                    textFormat: Text.PlainText
                                    font.family: Theme.fontFamilyMono
                                    font.pixelSize: 11
                                    color: Theme.textSecondary
                                }
                            }

                            HoverHandler { id: recHover; cursorShape: Qt.PointingHandCursor }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.controller.openFile(String(recRow.modelData.filePath))
                            }
                        }
                    }
                }
            }
        }
    }
}
