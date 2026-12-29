import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Read-only view of the QML code with basic syntax highlighting.
Rectangle {
    id: root

    property string code

    function highlighted(code: string): string {
        const escape = text => text.replace(/&/g, "&amp;").replace(/</g, "&lt;")
        const paint = (text, color) => `<font color="${color}">${escape(text)}</font>`

        const keywords = "property|readonly|required|component|function|const|let"
                       + "|return|if|else|for|this|true|false|null|import"
                       + "|var|bool|int|real|string|list"

        // comments, strings, keywords, names of types, names of properties
        const tokens = new RegExp(
            /(\/\/.*)|("[^"\n]*"|`[^`]*`)/.source
            + `|\\b(${keywords})\\b`
            + /|\b([A-Z]\w*)\b|\b([a-z][\w.]*)(?=:)/.source, "g")

        let result = ""
        let position = 0

        code.replace(tokens, (text, comment, string, keyword, type, property, offset) => {
            result += escape(code.slice(position, offset))
            result += paint(text, comment ? Theme.mutedText
                                : string ? Theme.green
                                : keyword ? Theme.orange
                                : type ? Theme.purple : Theme.blue)
            position = offset + text.length
        })

        return `<div style="white-space: pre">${result}${escape(code.slice(position))}</div>`
    }

    radius: 8
    color: Theme.surface
    border.color: Theme.border

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 4

        Label {
            Layout.minimumHeight: 22

            text: "Code"
            font.weight: Font.DemiBold
            verticalAlignment: Text.AlignVCenter
        }

        ScrollView {
            id: scrollView

            Layout.fillWidth: true
            Layout.fillHeight: true

            clip: true

            TextEdit {
                textFormat: TextEdit.RichText
                text: root.highlighted(root.code)

                readOnly: true
                selectByMouse: true
                color: Theme.text
                selectionColor: Theme.accent
                selectedTextColor: Theme.accentText
                font.family: Theme.monospaceFont
                font.pixelSize: Theme.smallFontSize
            }
        }
    }
}
