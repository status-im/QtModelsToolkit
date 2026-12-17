#include "demosourcemodel.h"

#include <QRandomGenerator>

#include <algorithm>
#include <numeric>
#include <vector>

DemoSourceModel::DemoSourceModel(QObject* parent)
    : QAbstractListModel(parent)
{
    connect(this, &QAbstractItemModel::rowsInserted,
            this, &DemoSourceModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved,
            this, &DemoSourceModel::countChanged);
    connect(this, &QAbstractItemModel::layoutChanged,
            this, &DemoSourceModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset,
            this, &DemoSourceModel::countChanged);
}

int DemoSourceModel::count() const
{
    return m_items.size();
}

int DemoSourceModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant DemoSourceModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};

    const auto& item = m_items.at(index.row());

    switch (role) {
    case NameRole: {
        const auto name = QStringLiteral("Item %1").arg(item.number);
        return item.revision
                ? name + QStringLiteral(" (edit %1)").arg(item.revision) : name;
    }
    case NumberRole:
        return item.number;
    case EvenRole:
        return item.number % 2 == 0;
    }

    return {};
}

QHash<int, QByteArray> DemoSourceModel::roleNames() const
{
    return {
        { NameRole, "name" }, { NumberRole, "number" }, { EvenRole, "even" }
    };
}

void DemoSourceModel::insertItems(int row, int count)
{
    if (row < 0 || row > m_items.size() || count < 1)
        return;

    beginInsertRows({}, row, row + count - 1);

    for (int i = 0; i < count; i++)
        m_items.insert(row + i, createItem());

    endInsertRows();
}

void DemoSourceModel::removeItems(int row, int count)
{
    if (row < 0 || count < 1 || row + count > m_items.size())
        return;

    beginRemoveRows({}, row, row + count - 1);
    m_items.erase(m_items.begin() + row, m_items.begin() + row + count);
    endRemoveRows();
}

void DemoSourceModel::moveItems(int from, int to, int count)
{
    if (from < 0 || to < 0 || count < 1 || from == to
            || from + count > m_items.size() || to + count > m_items.size())
        return;

    beginMoveRows({}, from, from + count - 1, {}, to > from ? to + count : to);

    const auto begin = m_items.begin();

    if (to > from)
        std::rotate(begin + from, begin + from + count, begin + to + count);
    else
        std::rotate(begin + to, begin + from, begin + from + count);

    endMoveRows();
}

void DemoSourceModel::edit(int row)
{
    if (row < 0 || row >= m_items.size())
        return;

    m_items[row].revision++;
    emit dataChanged(index(row), index(row), { NameRole });
}

void DemoSourceModel::shuffle(bool removeLast)
{
    if (m_items.isEmpty())
        return;

    emit layoutAboutToBeChanged();

    // previous rows in the new order
    std::vector<int> rows(m_items.size());
    std::iota(rows.begin(), rows.end(), 0);
    std::shuffle(rows.begin(), rows.end(), *QRandomGenerator::global());

    if (removeLast)
        rows.pop_back();

    const auto previousItems = m_items;
    m_items.clear();

    for (const auto row : rows)
        m_items << previousItems.at(row);

    const auto from = persistentIndexList();
    QModelIndexList to;

    for (const auto& idx : from) {
        const auto it = std::find(rows.cbegin(), rows.cend(), idx.row());
        to << (it == rows.cend() ? QModelIndex{}
                                 : index(std::distance(rows.cbegin(), it)));
    }

    changePersistentIndexList(from, to);

    emit layoutChanged();
}

void DemoSourceModel::reset(int count)
{
    beginResetModel();
    m_items.clear();

    for (int i = 0; i < count; i++)
        m_items << createItem();

    endResetModel();
}

DemoSourceModel::Item DemoSourceModel::createItem()
{
    return { m_nextNumber++, 0 };
}
