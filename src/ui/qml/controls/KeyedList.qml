import QtQuick

// Keeps the rows of a view in step with a list that arrives whole each time. A Repeater over
// the list itself would make every row anew at each change; here a row stays while its key
// does, so its own changes can move and it keeps the focus. A delegate takes the role `key`
// and reads its row from `byKey`.
QtObject {
    id: keyed

    // The list as it is now: maps that each hold a different `keyName`.
    property var rows: []
    property string keyName: "key"
    // What has left stays known, for rows on their way out.
    property var byKey: ({})
    readonly property ListModel model: ListModel {}

    onRowsChanged: sync()

    function sync() {
        const known = Object.assign({}, keyed.byKey)
        const wanted = rows.map(row => String(row[keyed.keyName]))
        rows.forEach((row, index) => known[wanted[index]] = row)
        keyed.byKey = known

        for (let index = model.count - 1; index >= 0; --index) {
            if (!wanted.includes(model.get(index).key))
                model.remove(index)
        }
        wanted.forEach((key, index) => keyed.place(key, index))
    }

    function place(key, index) {
        for (let at = index; at < model.count; ++at) {
            if (model.get(at).key !== key)
                continue
            if (at !== index)
                model.move(at, index, 1)
            return
        }
        model.insert(index, { key: key })
    }
}
