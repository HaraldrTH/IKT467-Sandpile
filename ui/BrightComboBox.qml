import QtQuick
import QtQuick.Controls

ComboBox {
    id: combo
    palette.text: "#F2F6FF"
    palette.buttonText: "#F2F6FF"
    palette.base: "#314D70"
    contentItem: Text {
        leftPadding: 10
        rightPadding: 26
        text: combo.displayText
        color: combo.enabled ? "#F2F6FF" : "#C0CFE0"
        font: combo.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Text {
        x: combo.width - width - 9
        anchors.verticalCenter: parent.verticalCenter
        text: "▾"
        color: "#F2F6FF"
        font.pixelSize: 16
    }
    background: Rectangle {
        radius: 5
        color: combo.pressed ? "#466587" : "#314D70"
        border.color: combo.activeFocus ? "#9EDCFF" : "#6683A6"
    }
    delegate: ItemDelegate {
        required property int index
        required property var modelData
        width: combo.width
        highlighted: combo.highlightedIndex === index
        contentItem: Text {
            text: typeof modelData === "string" ? modelData : combo.textAt(index)
            color: "#F2F6FF"
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle { color: highlighted ? "#466587" : "#263B55" }
    }
    popup: Popup {
        y: combo.height
        width: combo.width
        implicitHeight: Math.min(contentItem.implicitHeight, 270)
        padding: 1
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: combo.popup.visible ? combo.delegateModel : null
            currentIndex: combo.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator { }
        }
        background: Rectangle { radius: 5; color: "#263B55"; border.color: "#6683A6" }
    }
}
