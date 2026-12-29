import QtQuick

import QtModelsToolkit

// Collects signals emitted by the given model. Other events can be added with
// the add method.
Item {
    id: root

    property var model
    property string title

    // When set, the log maintains a list of values of that role using only
    // ranges provided in signals. The list must be always the same as the
    // content of the model.
    property string checkedRole
    property bool consistent: true

    readonly property ListModel entries: ListModel {}

    property var pendingEntries: []
    property var values: []

    // The content has to be read again after a reset, but not in the handler.
    // Handlers from QML are called before slots from C++, so models based on
    // QSortFilterProxyModel may still have the previous content there.
    property bool valuesOutdated: true

    visible: false

    onModelChanged: {
        valuesOutdated = true
        Qt.callLater(refreshOutdatedValues)
    }

    function add(name: string, details = "") {
        pendingEntries.push({ name, details: String(details) })
        Qt.callLater(flush)
    }

    function clear() {
        pendingEntries = []
        entries.clear()
    }

    function flush() {
        const limit = 200

        if (pendingEntries.length >= limit)
            entries.clear()

        entries.append(pendingEntries.slice(-limit))
        pendingEntries = []

        if (entries.count > limit)
            entries.remove(0, entries.count - limit)

        refreshOutdatedValues()

        if (checkedRole)
            consistent = JSON.stringify(values) === JSON.stringify(modelValues())
    }

    // returns true if the values were read again and are up to date
    function refreshOutdatedValues() {
        if (!valuesOutdated)
            return false

        values = modelValues()
        valuesOutdated = false
        return true
    }

    function valueAt(row: int): var {
        return ModelQuery.get(model, row, checkedRole)
    }

    function modelValues(): var {
        const result = []

        if (checkedRole && model) {
            for (let i = 0; i < model.rowCount(); i++)
                result.push(valueAt(i))
        }

        return result
    }

    function rangeText(first: int, last: int): string {
        return first === last ? `row ${first}` : `rows ${first}-${last}`
    }

    function rolesText(roles: var): string {
        const names = ModelQuery.roleNames(model).filter(
            name => roles.includes(ModelQuery.roleByName(model, name)))

        return names.length ? names.sort().join(", ") : "all roles"
    }

    Connections {
        target: root.model ?? null

        function onRowsInserted(parent, first, last) {
            if (root.checkedRole && !root.refreshOutdatedValues()) {
                for (let i = first; i <= last; i++)
                    root.values.splice(i, 0, root.valueAt(i))
            }

            root.add("rowsInserted", root.rangeText(first, last))
        }

        function onRowsRemoved(parent, first, last) {
            if (!root.refreshOutdatedValues())
                root.values.splice(first, last - first + 1)

            root.add("rowsRemoved", root.rangeText(first, last))
        }

        function onRowsMoved(parent, first, last, destinationParent, destination) {
            if (!root.refreshOutdatedValues()) {
                const count = last - first + 1
                const moved = root.values.splice(first, count)

                root.values.splice(destination > first ? destination - count
                                                       : destination, 0, ...moved)
            }

            root.add("rowsMoved", `${root.rangeText(first, last)} to ${destination}`)
        }

        function onDataChanged(topLeft, bottomRight, roles) {
            const checked = root.checkedRole && (roles.length === 0 || roles.includes(
                ModelQuery.roleByName(root.model, root.checkedRole)))

            if (!root.refreshOutdatedValues() && checked) {
                for (let i = topLeft.row; i <= bottomRight.row; i++)
                    root.values[i] = root.valueAt(i)
            }

            root.add("dataChanged", `${root.rangeText(topLeft.row, bottomRight.row)}`
                     + ` (${root.rolesText(roles)})`)
        }

        function onLayoutChanged() {
            root.valuesOutdated = true
            root.add("layoutChanged")
        }

        function onModelReset() {
            root.valuesOutdated = true
            root.add("modelReset")
        }
    }
}
