#include "qtmodelstoolkit/testing/treemodel.h"

#include <algorithm>
#include <vector>

namespace qtmt {

struct TreeModel::Node {
    QString name;
    Node* parent = nullptr;
    std::vector<std::unique_ptr<Node>> children;
};

TreeModel::TreeModel(const QStringList& names)
    : m_root(std::make_unique<Node>())
{
    for (const auto& name : names)
        insert(name, rowCount());
}

TreeModel::~TreeModel() = default;

QModelIndex TreeModel::index(int row, int column, const QModelIndex& parent) const
{
    if (!hasIndex(row, column, parent))
        return {};

    return createIndex(row, column, node(parent)->children[row].get());
}

QModelIndex TreeModel::parent(const QModelIndex& index) const
{
    if (!index.isValid() || node(index)->parent == m_root.get())
        return {};

    const auto parentNode = node(index)->parent;
    const auto& siblings = parentNode->parent->children;
    const auto it = std::find_if(siblings.cbegin(), siblings.cend(),
                                 [parentNode](const auto& sibling) {
        return sibling.get() == parentNode;
    });

    return createIndex(static_cast<int>(it - siblings.cbegin()), 0, parentNode);
}

int TreeModel::rowCount(const QModelIndex& parent) const
{
    return static_cast<int>(node(parent)->children.size());
}

int TreeModel::columnCount(const QModelIndex& /*parent*/) const
{
    return 1;
}

QHash<int, QByteArray> TreeModel::roleNames() const
{
    return {{ Qt::UserRole, "name" }};
}

QVariant TreeModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || role != Qt::UserRole)
        return {};

    return node(index)->name;
}

void TreeModel::insert(const QString& name, int row, const QModelIndex& parent)
{
    auto& children = node(parent)->children;

    auto newNode = std::make_unique<Node>();
    newNode->name = name;
    newNode->parent = node(parent);

    beginInsertRows(parent, row, row);
    children.insert(children.begin() + row, std::move(newNode));
    endInsertRows();
}

void TreeModel::remove(int row, const QModelIndex& parent)
{
    auto& children = node(parent)->children;

    beginRemoveRows(parent, row, row);
    children.erase(children.begin() + row);
    endRemoveRows();
}

void TreeModel::rename(const QString& name, const QModelIndex& index)
{
    node(index)->name = name;
    emit dataChanged(index, index, { Qt::UserRole });
}

bool TreeModel::move(int row, const QModelIndex& from, int destinationRow,
                     const QModelIndex& to)
{
    const auto source = node(from);
    const auto destination = node(to);

    if (!beginMoveRows(from, row, row, to, destinationRow))
        return false;

    auto moved = std::move(source->children[row]);
    source->children.erase(source->children.begin() + row);

    if (source == destination && destinationRow > row)
        destinationRow--;

    moved->parent = destination;
    destination->children.insert(destination->children.begin() + destinationRow,
                                 std::move(moved));
    endMoveRows();

    return true;
}

void TreeModel::reset()
{
    beginResetModel();
    endResetModel();
}

TreeModel::Node* TreeModel::node(const QModelIndex& index) const
{
    return index.isValid() ? static_cast<Node*>(index.internalPointer())
                           : m_root.get();
}

} // namespace qtmt
