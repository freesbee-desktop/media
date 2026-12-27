pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Freesbee.UI
import Freesbee.Media

Item {
    id: root

    required property MediaController controller

    readonly property color cyanPillBg: Theme.dark ? Qt.rgba(56 / 255, 189 / 255, 248 / 255, 0.16) : Theme.infoSubtle
    readonly property color cyanPillFg: Theme.dark ? "#7DD3FC" : "#0369A1"

    Rectangle {
        anchors.fill: parent
        anchors.margins: 18
        radius: Theme.radiusLg
        color: Theme.surface
        border.color: Theme.border
        border.width: 1

        RowLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 18

            // Cover art placeholder / vinyl emblem
            Rectangle {
                Layout.preferredWidth: 136
                Layout.preferredHeight: 136
                Layout.minimumWidth: 136
                Layout.minimumHeight: 136
                radius: Theme.radiusMd
                color: "#1B3552"

                Rectangle {
                    anchors.centerIn: parent
                    width: 92
                    height: 92
                    radius: 46
                    color: "#14283D"
                    border.color: "#F5B700"
                    border.width: 3

                    Rectangle {
                        anchors.centerIn: parent
                        width: 28
                        height: 28
                        radius: 14
                        color: "#F5B700"

                        Rectangle {
                            anchors.centerIn: parent
                            width: 10
                            height: 10
                            radius: 5
                            color: "#14283D"
                        }
                    }
                }
            }

            // Track tags & folder position
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 4

                Rectangle {
                    visible: root.controller.codecBadge !== ""
                    Layout.preferredWidth: fmtLbl.implicitWidth + 14
                    Layout.preferredHeight: 20
                    radius: 5
                    color: root.cyanPillBg

                    Text {
                        id: fmtLbl
                        anchors.centerIn: parent
                        text: root.controller.codecBadge
                        textFormat: Text.PlainText
                        font.family: Theme.fontFamilyMono
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                        color: root.cyanPillFg
                    }
                }

                Item { Layout.preferredHeight: 4 }

                Text {
                    Layout.fillWidth: true
                    text: root.controller.mediaTitle
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: 18
                    font.weight: Font.Bold
                    color: Theme.textPrimary
                }

                Text {
                    Layout.fillWidth: true
                    text: root.controller.mediaArtist
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: 13
                    color: Theme.textSecondary
                }

                Text {
                    Layout.fillWidth: true
                    text: root.controller.mediaAlbum
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                    color: Theme.textDisabled
                }

                Item { Layout.fillHeight: true }

                Text {
                    Layout.fillWidth: true
                    visible: root.controller.folderPositionText !== ""
                    text: root.controller.folderPositionText
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                    color: Theme.textDisabled
                }
            }
        }
    }
}
