pragma ComponentBehavior: Bound
import QtQuick

// Each style delegate attaches to its own Plasma item. A JS array as the
// Instantiator model would recreate *every* delegate on any insertion and
// could restore stale bindings over the new ones. Order is immaterial here.
Instantiator {
    required property var items
    model: ListModel { id: live }

    // Let Plasma finish populating/reparenting its delegates in this turn.
    onItemsChanged: Qt.callLater(sync)
    function sync(): void {
        const fresh = new Set(items)
        for (let i = live.count - 1; i >= 0; --i) {
            if (!fresh.delete(live.get(i).targetItem)) live.remove(i)
        }
        for (const item of fresh) if (item) live.append({targetItem: item})
    }
}
