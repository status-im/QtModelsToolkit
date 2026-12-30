import QtQuick

// ListModel with the set of operations expected by SourcePanel, the same as
// provided by DemoSourceModel.
ListModel {
    id: root

    // content set at the beginning and restored by reset
    property var initialItems: []

    // returns a new item, called with the consecutive number
    property var createItem: number => ({ name: `Item ${number}` })

    // returns changed roles of the given item
    property var editItem: item => ({ name: `${item.name}*` })

    property int nextNumber: 1

    function insertItems(row: int, itemCount = 1) {
        for (let i = 0; i < itemCount; i++)
            insert(row + i, createItem(nextNumber++))
    }

    function removeItems(row: int, itemCount = 1) {
        remove(row, itemCount)
    }

    function moveItems(from: int, to: int, itemCount = 1) {
        move(from, to, itemCount)
    }

    function edit(row: int) {
        set(row, editItem(get(row)))
    }

    function shuffle() {
        for (let i = count - 1; i > 0; i--) {
            const row = Math.floor(Math.random() * (i + 1))

            if (row !== i)
                move(row, i, 1)
        }
    }

    function reset() {
        nextNumber = initialItems.length + 1
        clear()
        append(initialItems)
    }

    onInitialItemsChanged: reset()
}
