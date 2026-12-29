#include "qtmodelstoolkit/movablemodel.h"

#include <algorithm>
#include <numeric>

#include <QDebug>

namespace qtmt {

/*!
    \qmltype MovableModel
    \inherits QAbstractListModel
    \inqmlmodule QtModelsToolkit
    \ingroup ProxyModels
    \brief Proxy model allowing freely reorder rows without modifying the source model.
*/
MovableModel::MovableModel(QObject* parent)
    : QAbstractListModel{parent}
{
}

void MovableModel::setSourceModel(QAbstractItemModel* sourceModel)
{
    if (m_sourceModel == sourceModel)
        return;

    beginResetModel();

    if (m_sourceModel != nullptr)
        disconnect(m_sourceModel, nullptr, this, nullptr);

    m_sourceModel = sourceModel;
    m_rowsChanging = false;
    syncOrderInternal();
    emit sourceModelChanged();

    endResetModel();
}

/*!
    \qmlproperty QAbstractItemModel* MovableModel::sourceModel

    The model whose rows are exposed. When the model is destroyed, the property
    is set to null and the proxy is reset asynchronously, after returning to the
    event loop. Until then the proxy has no rows if the order was synced, otherwise
    the rows are exposed as empty ones.
*/
QAbstractItemModel* MovableModel::sourceModel() const
{
    return m_sourceModel;
}

int MovableModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;

    if (!m_synced)
        return m_indexes.size();

    if (m_sourceModel == nullptr)
        return 0;

    return m_sourceModel->rowCount();
}

QVariant MovableModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};

    if (!m_synced)
        return m_indexes.at(index.row()).data(role);

    if (m_sourceModel == nullptr)
        return {};

    return m_sourceModel->index(index.row(), index.column()).data(role);
}

QHash<int, QByteArray> MovableModel::roleNames() const
{
    if (m_sourceModel == nullptr)
        return {};

    return m_sourceModel->roleNames();
}

/*!
    \qmlmethod void MovableModel::desyncOrder()

    Explicitly desynchronize order. It means that reorders within source model
    won't be reflected in the proxy. Has no effect when the order is already
    desynchronized.
*/
void MovableModel::desyncOrder()
{
    if (!m_synced)
        return;

    desyncOrderInternal();
    emit syncedChanged();
}

/*
    Switches to the desynced state without emitting syncedChanged. It must be
    emitted by the caller when content of the model is ready.
*/
void MovableModel::desyncOrderInternal()
{
    m_indexes.clear();

    if (m_sourceModel != nullptr)
    {
        connectSignals(false);

        auto count = m_sourceModel->rowCount();
        m_indexes.reserve(count);

        for (auto i = 0; i < count; i++)
            m_indexes.emplace_back(m_sourceModel->index(i, 0));
    }

    m_synced = false;
}

/*!
    \qmlmethod void MovableModel::syncOrder()

    Restores the order of the source in a proxy and marks the proxy as synced.

    Like \l move, it cannot be called while rows are being changed, e.g. in a
    handler of \c rowsRemoved. Such call is ignored with a warning.
*/
void MovableModel::syncOrder()
{
    if (m_synced || m_sourceModel == nullptr || !isReorderingAllowed("syncOrder"))
        return;

    emit layoutAboutToBeChanged();
    syncOrderInternal();
    emit layoutChanged();
}

void MovableModel::syncOrderInternal()
{
    if (m_sourceModel) {
        connectSignals(true);

        for (std::size_t i = 0; i < m_indexes.size(); ++i) {
            const QModelIndex idx = m_indexes[i];

            if (!idx.isValid() || i == static_cast<size_t>(idx.row()))
                continue;

            changePersistentIndex(index(i, 0), index(idx.row(), 0));
        }
    }

    m_indexes.clear();
    m_rowsChanging = false;

    if (!m_synced) {
        m_synced = true;
        emit syncedChanged();
    }
}

/*!
    \qmlmethod void MovableModel::move(from, to, count)

    Moves rows in the same way as ListModel::move.
*/
void MovableModel::move(int from, int to, int count)
{
    const int rows = rowCount();
    if (from < 0 || to < 0 || count <= 0
            || from + count > rows || to + count > rows) {
        qWarning() << "MovableModel: move: out of range";
        return;
    }

    if (from == to || !isReorderingAllowed("move"))
        return;

    const int sourceFirst = from;
    const int sourceLast = from + count - 1;
    const int destinationRow = to < from ? to : to + count;

    const bool wasSynced = m_synced;

    if (wasSynced)
        desyncOrderInternal();

    m_rowsChanging = true;
    beginMoveRows({}, sourceFirst, sourceLast, {}, destinationRow);

    std::vector<QPersistentModelIndex> movedIndexes;
    movedIndexes.reserve(count);

    std::move(m_indexes.begin() + sourceFirst,
              m_indexes.begin() + sourceLast + 1,
              std::back_insert_iterator(movedIndexes));
    m_indexes.erase(m_indexes.begin() + sourceFirst,
                    m_indexes.begin() + sourceLast + 1);
    m_indexes.insert(m_indexes.begin() + to,
                     std::move_iterator(movedIndexes.begin()),
                     std::move_iterator(movedIndexes.end()));

    m_rowsChanging = false;
    endMoveRows();

    // Emitted when the move is finished because handlers may sync the order. It
    // may be also already synced by a handler of rowsMoved.
    if (wasSynced && !m_synced)
        emit syncedChanged();
}

/*!
    \qmlmethod list<int> MovableModel::order()

    Returns list where every entry indicates position of given index of a proxy
    in a source model.
*/
QVector<int> MovableModel::order() const
{
    QVector<int> order(rowCount());

    if (!m_synced)
        std::transform(m_indexes.begin(), m_indexes.end(), order.begin(),
                       [](auto& idx) { return idx.row(); });
    else
        std::iota(order.begin(), order.end(), 0);

    return order;
}

/*!
    \qmlproperty bool MovableModel::synced

    This read-only properties specifies if the rows order of the proxy is
    synced with the rows order of the source model. When true, rows moves of the
    source model are directly reflected in the proxy model.

    Synced property becomes false when \l move or \l desyncOrder are called. In
    case of \l move the change is notified after moving rows.
*/
bool MovableModel::synced() const
{
    return m_synced;
}

void MovableModel::resetInternalData()
{
    QAbstractListModel::resetInternalData();

    // The reset already notifies about the change, emitting layout change
    // signals in the middle of it would be invalid.
    if (!m_synced)
        syncOrderInternal();
}

void MovableModel::syncedSourceRowsAboutToBeInserted(const QModelIndex& parent,
                                                     int first, int last)
{
    if (!parent.isValid())
        beginInsertRows({}, first, last);
}

void MovableModel::syncedSourceRowsInserted(const QModelIndex& parent)
{
    if (!parent.isValid())
        endInsertRows();
}

void MovableModel::syncedSourceRowsAboutToBeRemoved(const QModelIndex& parent,
                                                    int first, int last)
{
    if (!parent.isValid())
        beginRemoveRows({}, first, last);
}

void MovableModel::syncedSourceRowsRemoved(const QModelIndex& parent)
{
    if (!parent.isValid())
        endRemoveRows();
}

void MovableModel::syncedSourceRowsAboutToBeMoved(
        const QModelIndex& sourceParent, int sourceStart, int sourceEnd,
        const QModelIndex& destinationParent, int destinationRow)
{
    if (!sourceParent.isValid() && !destinationParent.isValid())
        beginMoveRows({}, sourceStart, sourceEnd, {}, destinationRow);
}

void MovableModel::syncedSourceRowsMoved(
        const QModelIndex& sourceParent, int /*sourceStart*/, int /*sourceEnd*/,
        const QModelIndex& destinationParent)
{
    if (!sourceParent.isValid() && !destinationParent.isValid())
        endMoveRows();
}

void MovableModel::syncedSourceDataChanged(const QModelIndex& topLeft,
                                           const QModelIndex& bottomRight,
                                           const QVector<int>& roles)
{
    if (topLeft.parent().isValid())
        return;

    emit dataChanged(index(topLeft.row(), topLeft.column()),
                     index(bottomRight.row(), bottomRight.column()), roles);
}

void MovableModel::sourceLayoutAboutToBeChanged(
        const QList<QPersistentModelIndex>& /*parents*/,
        QAbstractItemModel::LayoutChangeHint hint)
{
    emit layoutAboutToBeChanged({}, hint);

    const auto persistentIndexes = persistentIndexList();

    for (const QModelIndex& persistentIndex: persistentIndexes) {
        m_proxyIndexes << persistentIndex;
        Q_ASSERT(persistentIndex.isValid());
        const auto srcIndex = m_sourceModel->index(
                    persistentIndex.row(),
                    persistentIndex.column());

        Q_ASSERT(srcIndex.isValid());
        m_layoutChangePersistentIndexes << srcIndex;
    }
}

void MovableModel::sourceLayoutChanged(
        const QList<QPersistentModelIndex>& /*parents*/,
        QAbstractItemModel::LayoutChangeHint hint)
{
    for (int i = 0; i < m_proxyIndexes.size(); ++i) {
        auto p = m_layoutChangePersistentIndexes.at(i);
        changePersistentIndex(m_proxyIndexes.at(i), index(
                                  p.row(), p.column(), p.parent()));
    }

    m_layoutChangePersistentIndexes.clear();
    m_proxyIndexes.clear();

    emit layoutChanged({}, hint);
}

void MovableModel::desyncedSourceDataChanged(const QModelIndex& topLeft,
                                     const QModelIndex& bottomRight,
                                     const QVector<int>& roles)
{
    if (topLeft.parent().isValid())
        return;

    int first = -1;
    int last = -1;

    for (std::size_t i = 0; i < m_indexes.size(); i++) {
        const auto sourceRow = m_indexes[i].row();

        if (sourceRow < topLeft.row() || sourceRow > bottomRight.row())
            continue;

        if (first == -1)
            first = i;

        last = i;
    }

    if (first == -1)
        return;

    // Single range covering all changed rows, which may be scattered
    emit dataChanged(index(first), index(last), roles);
}

void MovableModel::sourceRowsInserted(const QModelIndex& parent, int first,
                                      int last)
{
    if (parent.isValid())
        return;

    int oldCount = m_indexes.size();
    int insertCount = last - first + 1;

    // The source may have more rows if they were moved from a nested level
    const int position = std::min(first, oldCount);

    m_rowsChanging = true;
    beginInsertRows({}, position, position + insertCount - 1);

    m_indexes.reserve(m_indexes.size() + insertCount);

    for (auto i = first; i <= last; i++)
        m_indexes.emplace_back(m_sourceModel->index(i, 0));

    std::rotate(m_indexes.begin() + position, m_indexes.begin() + oldCount,
                m_indexes.end());

    m_rowsChanging = false;
    endInsertRows();
}

void MovableModel::sourceRowsAboutToBeRemoved(const QModelIndex& parent,
                                              int first, int last)
{
    if (parent.isValid())
        return;

    Q_ASSERT(!m_synced);

    std::vector<int> indicesToRemove;
    indicesToRemove.reserve(last - first + 1);

    for (std::size_t i = 0; i < m_indexes.size(); i++) {
        const QPersistentModelIndex& idx = m_indexes.at(i);

        if (idx.row() >= first && idx.row() <= last)
            indicesToRemove.push_back(i);
    }

    removeScatteredRows(indicesToRemove);
}

/*
    Order of the source is not relevant in the desynced state, but some models
    also add or remove rows within the layout change. Removed rows are removed,
    the new ones are appended.
*/
void MovableModel::desyncedSourceLayoutChanged()
{
    const auto count = m_sourceModel->rowCount();

    std::vector<int> removedRows;
    std::vector<bool> isPresent(count, false); // by row of the source

    for (std::size_t i = 0; i < m_indexes.size(); i++) {
        const auto sourceRow = m_indexes[i].row();

        if (sourceRow >= 0 && sourceRow < count)
            isPresent[sourceRow] = true;
        else
            removedRows.push_back(i);
    }

    m_rowsChanging = true;
    removeScatteredRows(removedRows);

    // source replaced by a handler of rowsRemoved
    if (m_synced)
        return;

    std::vector<QPersistentModelIndex> newIndexes;

    for (auto i = 0; i < count; i++) {
        if (!isPresent[i])
            newIndexes.emplace_back(m_sourceModel->index(i, 0));
    }

    if (newIndexes.empty()) {
        m_rowsChanging = false;
        return;
    }

    const int oldCount = m_indexes.size();
    const int newCount = newIndexes.size();

    beginInsertRows({}, oldCount, oldCount + newCount - 1);

    m_indexes.insert(m_indexes.end(), std::move_iterator(newIndexes.begin()),
                     std::move_iterator(newIndexes.end()));

    m_rowsChanging = false;
    endInsertRows();
}

/*
    Removes given rows, provided in ascending order, notifying about every
    continuous range separately.
*/
void MovableModel::removeScatteredRows(const std::vector<int>& rows)
{
    if (rows.empty())
        return;

    std::vector<std::pair<int, int>> sequences;
    auto sequenceBegin = rows.front();
    auto sequenceEnd = sequenceBegin;

    for (std::size_t i = 1; i < rows.size(); i++) {
        auto idxToRemove = rows[i];

        if (idxToRemove - sequenceEnd == 1) {
            sequenceEnd = idxToRemove;
            continue;
        }

        sequences.emplace_back(sequenceBegin, sequenceEnd);
        sequenceBegin = idxToRemove;
        sequenceEnd = idxToRemove;
    }

    sequences.emplace_back(sequenceBegin, sequenceEnd);

    auto end = sequences.crend();

    for (auto it = sequences.crbegin(); it != end; it++) {
        beginRemoveRows({}, it->first, it->second);

        m_indexes.erase(m_indexes.begin() + it->first,
                        m_indexes.begin() + it->second + 1);

        endRemoveRows();

        // source replaced by a handler of rowsRemoved
        if (m_synced)
            return;
    }
}

/*
    Handlers of signals emitted while rows are being changed must not reorder
    them, as positions of the rows are already determined and the source may be
    still in the middle of the change.
*/
bool MovableModel::isReorderingAllowed(const char* method) const
{
    if (!m_rowsChanging)
        return true;

    qWarning().nospace() << "MovableModel: " << method << "() cannot be called "
                            "while rows are being changed, the call is ignored. "
                            "Use Qt.callLater() to call it later.";
    return false;
}

void MovableModel::connectSignals(bool synced)
{
    disconnect(m_sourceModel, nullptr, this, nullptr);

    // Connected first, to be up to date when the proxy notifies about changes
    const auto begin = [this] { m_rowsChanging = true; };
    const auto end = [this] { m_rowsChanging = false; };

    connect(m_sourceModel, &QAbstractItemModel::rowsAboutToBeInserted, this, begin);
    connect(m_sourceModel, &QAbstractItemModel::rowsInserted, this, end);
    connect(m_sourceModel, &QAbstractItemModel::rowsAboutToBeRemoved, this, begin);
    connect(m_sourceModel, &QAbstractItemModel::rowsRemoved, this, end);
    connect(m_sourceModel, &QAbstractItemModel::rowsAboutToBeMoved, this, begin);
    connect(m_sourceModel, &QAbstractItemModel::rowsMoved, this, end);
    connect(m_sourceModel, &QAbstractItemModel::layoutAboutToBeChanged, this, begin);
    connect(m_sourceModel, &QAbstractItemModel::layoutChanged, this, end);

    if (synced) {
        connect(m_sourceModel, &QAbstractItemModel::rowsAboutToBeInserted, this,
                &MovableModel::syncedSourceRowsAboutToBeInserted);

        connect(m_sourceModel, &QAbstractItemModel::rowsInserted, this,
                &MovableModel::syncedSourceRowsInserted);

        connect(m_sourceModel, &QAbstractItemModel::rowsAboutToBeRemoved, this,
                &MovableModel::syncedSourceRowsAboutToBeRemoved);

        connect(m_sourceModel, &QAbstractItemModel::rowsRemoved, this,
                &MovableModel::syncedSourceRowsRemoved);

        connect(m_sourceModel, &QAbstractItemModel::rowsAboutToBeMoved, this,
                &MovableModel::syncedSourceRowsAboutToBeMoved);

        connect(m_sourceModel, &QAbstractItemModel::rowsMoved, this,
                &MovableModel::syncedSourceRowsMoved);

        connect(m_sourceModel, &QAbstractItemModel::dataChanged, this,
                &MovableModel::syncedSourceDataChanged);

        connect(m_sourceModel, &QAbstractItemModel::layoutAboutToBeChanged, this,
                &MovableModel::sourceLayoutAboutToBeChanged);

        connect(m_sourceModel, &QAbstractItemModel::layoutChanged, this,
                &MovableModel::sourceLayoutChanged);
    } else {
        connect(m_sourceModel, &QAbstractItemModel::dataChanged, this,
                &MovableModel::desyncedSourceDataChanged);

        connect(m_sourceModel, &QAbstractItemModel::rowsInserted, this,
                &MovableModel::sourceRowsInserted);

        connect(m_sourceModel, &QAbstractItemModel::rowsAboutToBeRemoved, this,
                &MovableModel::sourceRowsAboutToBeRemoved);

        connect(m_sourceModel, &QAbstractItemModel::layoutChanged, this,
                &MovableModel::desyncedSourceLayoutChanged);
    }

    connect(m_sourceModel, &QAbstractItemModel::modelAboutToBeReset, this,
            &MovableModel::beginResetModel);

    connect(m_sourceModel, &QAbstractItemModel::modelReset, this,
            &MovableModel::endResetModel);

    connect(m_sourceModel, &QAbstractItemModel::rowsMoved, this,
            [](const QModelIndex& sourceParent, int, int,
               const QModelIndex& destinationParent) {
        if (sourceParent.isValid() != destinationParent.isValid())
            qWarning() << "MovableModel: moving rows between the top level and "
                          "nested levels of the source model is not supported, "
                          "the move is ignored.";
    });

    // Other objects using that model (e.g. proxies) may not know yet that it's
    // destroyed, notifying immediately may lead to accessing it via them.
    connect(m_sourceModel, &QObject::destroyed, this, [this] {
        // replaced in the meantime
        if (m_sourceModel)
            return;

        beginResetModel();
        syncOrderInternal();
        endResetModel();

        emit sourceModelChanged();
    }, Qt::QueuedConnection);
}

} // namespace qtmt
