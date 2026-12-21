import QtQuick
import QtQuick.Controls
import "."

Item {
    id: root

    property string title: "Добро пожаловать в GViS"
    property string subtitle: "Установите GViS Visualization Tool на этот компьютер"

    Rectangle {
        anchors.fill: parent
        color: Theme.background
    }

    Column {
        anchors.centerIn: parent
        width: Math.min(parent.width - 64, 620)
        spacing: 16

        Label {
            width: parent.width
            text: root.title
            color: Theme.text
            font.pixelSize: 28
            font.bold: true
        }

        Label {
            width: parent.width
            text: root.subtitle
            color: Theme.secondaryText
            wrapMode: Text.WordWrap
            font.pixelSize: 15
        }

        Button {
            text: "Продолжить"
            padding: 12
            highlighted: true
        }
    }
}
