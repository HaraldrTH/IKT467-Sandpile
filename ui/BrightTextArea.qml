import QtQuick
import QtQuick.Controls

TextArea {
    id: area
    color: "#F2F6FF"
    selectedTextColor: "#FFFFFF"
    selectionColor: "#347AA6"
    placeholderTextColor: "#C0CFE0"
    background: Rectangle {
        radius: 5
        color: "#314D70"
        border.color: area.activeFocus ? "#9EDCFF" : "#6683A6"
    }
}
