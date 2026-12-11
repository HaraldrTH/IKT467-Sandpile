import QtQuick
import QtQuick.Controls

SpinBox {
    id: spin
    palette.text: "#F2F6FF"
    palette.buttonText: "#F2F6FF"
    palette.base: "#314D70"
    editable: true
    contentItem: TextInput {
        z: 2
        text: spin.textFromValue(spin.value, spin.locale)
        font: spin.font
        color: "#F2F6FF"
        selectionColor: "#347AA6"
        selectedTextColor: "#FFFFFF"
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !spin.editable
        validator: spin.validator
        inputMethodHints: Qt.ImhFormattedNumbersOnly
    }
    background: Rectangle {
        radius: 5
        color: spin.enabled ? "#314D70" : "#293B54"
        border.color: spin.activeFocus ? "#9EDCFF" : "#6683A6"
    }
}
