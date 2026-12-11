import QtQuick
import QtQuick.Controls

TextField {
    id: field
    color: enabled ? "#F2F6FF" : "#C0CFE0"
    selectedTextColor: "#FFFFFF"
    selectionColor: "#347AA6"
    placeholderTextColor: "#C0CFE0"
    background: Rectangle {
        radius: 5
        color: field.enabled ? "#314D70" : "#293B54"
        border.color: field.activeFocus ? "#9EDCFF" : "#6683A6"
        border.width: 1
    }
}
