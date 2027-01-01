// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QIdentityProxyModel>
#include <QPointer>
#include <QTimer>

// The native model outlives the sidebar loader. Keep only a handful of
// persistent row references in its lifetime, never app names in settings.
class TraySelection final : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;
    QList<QPersistentModelIndex> rows;
};

// Plasma's active and hidden proxies must see the *same* effectiveStatus.
// In particular, changing just their predicates would leave hidden items
// with compact keyboard, pointer and accessibility behaviour.
class TrayModel : public QIdentityProxyModel
{
    Q_OBJECT
public:
    explicit TrayModel(QObject *parent = nullptr) : QIdentityProxyModel(parent)
    {
        refresh.setSingleShot(true);
        connect(&refresh, &QTimer::timeout, this, &TrayModel::selectItems);
        auto defer = [this] { if (!frozen) refresh.start(0); };
        connect(this, &QAbstractItemModel::rowsInserted, this, defer);
        connect(this, &QAbstractItemModel::rowsRemoved, this, defer);
        connect(this, &QAbstractItemModel::rowsMoved, this, defer);
        connect(this, &QAbstractItemModel::layoutChanged, this, defer);
        connect(this, &QAbstractItemModel::modelReset, this, defer);
        connect(this, &QAbstractItemModel::dataChanged, this,
            [this, defer](const QModelIndex &, const QModelIndex &, const QList<int> &roles) {
                if (!publishing && (roles.isEmpty() || roles.contains(status) || roles.contains(id)
                    || roles.contains(type))) defer();
            });
    }

    Q_INVOKABLE bool configure(QAbstractItemModel *source, int activeValue, int passiveValue,
                               int capacity, const QStringList &shown, bool expanded)
    {
        if (!source || source == this) return false;
        if (source != sourceModel()) {
            const auto names = source->roleNames();
            const int effective = names.key("effectiveStatus", -1);
            const int identity = names.key("itemId", -1);
            const int kind = names.key("itemType", -1);
            if (effective < 0 || identity < 0 || kind < 0) return false;
            status = effective;
            id = identity;
            type = kind;
            setSourceModel(source);
            memory = source->findChild<TraySelection *>(Qt::FindDirectChildrenOnly);
            if (!memory) memory = new TraySelection(source);
            selected.clear();
        }
        active = activeValue;
        passive = passiveValue;
        limit = qBound(0, capacity, 5);
        pinned = shown;
        frozen = expanded;
        if (!frozen) selectItems();
        return true;
    }

    QVariant data(const QModelIndex &item, int role) const override
    {
        const auto raw = QIdentityProxyModel::data(item, role);
        if (role != status || !item.isValid()) return raw;
        if (selected.contains(item) && (frozen || raw.toInt() == active)) return active;
        return raw.toInt() == active ? QVariant(passive) : raw;
    }

    void multiData(const QModelIndex &item, QModelRoleDataSpan span) const override
    {
        QIdentityProxyModel::multiData(item, span);
        if (auto *value = span.dataForRole(status)) *value = data(item, status);
    }

private:
    void selectItems()
    {
        refresh.stop();
        if (frozen || !sourceModel()) return;
        // Select membership only. Native order, including a user's custom
        // sort, remains untouched. Keep incumbents on equal priority.
        QList<QPersistentModelIndex> buckets[6];
        for (int i = 0; i < rowCount(); ++i) {
            const auto item = index(i, 0);
            if (QIdentityProxyModel::data(item, status).toInt() != active) continue;
            const auto name = item.data(id).toString();
            // Both native pages remain in the overflow model. No pin or applet is changed.
            if (name == "org.kde.plasma.notifications" || name == "org.kde.plasma.clipboard") continue;
            const int priority = pinned.contains(name) ? 0 : item.data(type) == "Plasmoid" ? 2 : 4;
            buckets[priority + !memory->rows.contains(mapToSource(item))].append(item);
        }
        QList<QPersistentModelIndex> next;
        for (const auto &bucket : buckets)
            for (const auto &item : bucket)
                if (next.size() < limit) next.append(item);
        if (selected == next) return;
        selected = next;
        memory->rows.clear();
        for (const auto &item : selected) memory->rows.append(mapToSource(item));
        if (rowCount()) {
            publishing = true;
            Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, 0), {status});
            publishing = false;
        }
    }

    int status = -1, id = -1, type = -1;
    int active = -1, passive = -1, limit = 0;
    bool frozen = false, publishing = false;
    QStringList pinned;
    QPointer<TraySelection> memory;
    QList<QPersistentModelIndex> selected;
    QTimer refresh;
};
