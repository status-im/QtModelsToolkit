#include "qtmodelstoolkit/writableproxymodel.h"
#include <QSet>
#ifdef QT_DEBUG
#include <QAbstractItemModelTester>
#endif
#include <algorithm>
#include <memory>
#include <QDebug>

namespace qtmt {

/*!
    \qmltype WritableProxyModel
    \inherits QAbstractProxyModel
    \inqmlmodule QtModelsToolkit
    \ingroup ProxyModels
    \brief Proxy allowing editing and removing entries from the source model.

    WritableProxyModel is a \c QAbstractProxyModel that allows you to modify the
    data without modifying the source model. It is useful for implementing
    a "dirty" state for a model, where you can modify the data and then commit
    the changes to the source model.

    Supported features (reimplemented):
    \list
        \li \c setData
        \li \c setItemData
        \li \c removeRows
        \li \c insertRows
        \li \c moveRows (TODO)
        \li \c toVariantMap
        \li to be continued...
    \endlist

    Limitations:
    \list
        \li only 1 column (no grid models)
        \li no parent index (no tree models)
    \endlist

    When the source model is destroyed, the proxy is reset asynchronously, after
    returning to the event loop. Changes made in the proxy are discarded then.
*/

namespace {

// Takes parents provided by signals about layout changes, no parents means that
// the whole model is affected.
bool affectsTopLevel(const QList<QPersistentModelIndex>& parents)
{
    return parents.isEmpty()
            || std::any_of(parents.begin(), parents.end(),
                           [](const auto& parent) { return !parent.isValid(); });
}

} // unnamed namespace

template <typename T>
using IndexedValues = QHash<T /*key*/, QMap<int/*role*/, QVariant/*value*/>>;

class WritableProxyModelPrivate
{
public:
    explicit WritableProxyModelPrivate(WritableProxyModel& q)
        : q(q)
    {
    }

    WritableProxyModel& q;
    IndexedValues<QPersistentModelIndex> cache;
    IndexedValues<QModelIndex> insertedRows;
    QSet<QPersistentModelIndex> removedRows;
    QVector<int> proxyToSourceRowMapping;
    bool dirty{false};
    bool syncedRemovals{false};
    bool syncedRemovalsInitialized{false};

    void setData(const QModelIndex& index, const QVariant& value, int role);
    template<typename T>
    void setData(const QModelIndex& index, const QVariant& value, int role, IndexedValues<T>& indexedMap);

    QVariant data(const QModelIndex& index, int role, bool& found) const;
    template<typename T>
    QVariant data(const QModelIndex& index, int role, bool& found, const IndexedValues<T>& indexedMap) const;

    int proxyToSourceRow(int row) const;
    int sourceToProxyRow(int row) const;
    QVector<QPair<int, int>> sourceRowRangesBetween(int start, int end) const;

    // helpers for handling layoutChanged from source
    QList<QPersistentModelIndex> layoutChangePersistentIndexes;
    QModelIndexList proxyIndexes;

    void storePersitentIndexes();
    void updatePersistentIndexes();

    //Simple mapping. No sorting, no moving
    //TODO: add mapping for temporarily moved rows
    void createProxyToSourceRowMap();

    // role names are needed on every data() call, but some sources build them
    // each time
    mutable QHash<int, QByteArray> knownRoles;
    bool isRoleKnown(int role) const;

    void clear();
    void clearInvalidatedCache();
    // true if changes of the given source roles are not visible in the proxy
    bool overridesRoles(const QModelIndex& sourceIndex, const QVector<int>& roles) const;
    int countOffset() const;

    void moveFromCacheToInserted(const QModelIndex& sourceIndex);
    bool removeRows(int row, int count, const QModelIndex& parent = {});

    void adjustInsertedRowsBy(int start, int offset);
    void alignInsertedRowsAtBeginning();
    void keepInsertedRowsInRange();

    void checkForDirtyRemoval(const QModelIndex& sourceIndex, const QVector<int>& roles);

    //Fix for missing role names in source model
    void applyRoleNamesFix();
};

template<typename T>
void WritableProxyModelPrivate::setData(const QModelIndex& index, const QVariant& value, int role, IndexedValues<T>& indexedMap)
{
    auto valueMap = indexedMap.take(index);
    valueMap[role] = value;
    indexedMap.insert(index, valueMap);
}

void WritableProxyModelPrivate::setData(const QModelIndex& index, const QVariant& value, int role)
{
    if (proxyToSourceRowMapping[index.row()] >= 0)
    {
        setData(q.mapToSource(index), value, role, cache);
        return;
    }

    setData(index, value, role, insertedRows);
}

QVariant WritableProxyModelPrivate::data(const QModelIndex& index, int role, bool& found) const
{
    if (index.row() < 0 || index.row() >= proxyToSourceRowMapping.size())
    {
        found = false;
        return {};
    }

    if (proxyToSourceRowMapping[index.row()] >= 0) {
        // mapping calls index() of the source, which may be expensive
        if (cache.isEmpty())
            return {};

        //value in cache (updated role value)
        return data(q.mapToSource(index), role, found, cache);
    }

    //value in inserted rows
    return data(index, role, found, insertedRows);
}

template<typename T>
QVariant WritableProxyModelPrivate::data(const QModelIndex& index, int role, bool& found, const IndexedValues<T>& indexedMap) const
{
    // a lookup creates a temporary QPersistentModelIndex
    if (indexedMap.isEmpty())
        return {};

    QVariant value;
    auto it = indexedMap.find(index);
    if (it != indexedMap.end()) {
        auto valueMap = it.value();
        auto it2 = valueMap.find(role);
        if (it2 != valueMap.end()) {
            value = it2.value();
            found = true;
        }
    }

    return value;
}

int WritableProxyModelPrivate::proxyToSourceRow(int row) const
{
    if (row < 0 || row >= proxyToSourceRowMapping.size())
        return -1;

    return proxyToSourceRowMapping[row];
}

int WritableProxyModelPrivate::sourceToProxyRow(int row) const
{
    for (int i = 0; i < proxyToSourceRowMapping.size(); ++i)
    {
        if (proxyToSourceRowMapping[i] == row)
            return i;
    }
    return -1;
}

void WritableProxyModelPrivate::storePersitentIndexes()
{
    const auto persistentIndexes = q.persistentIndexList();

    for (const QModelIndex& persistentIndex: persistentIndexes) {

        Q_ASSERT(persistentIndex.isValid());
        const auto srcIndex = q.mapToSource(persistentIndex);

        if (srcIndex.isValid()) {
            proxyIndexes << persistentIndex;
            layoutChangePersistentIndexes << srcIndex;
        }
    }
}

void WritableProxyModelPrivate::updatePersistentIndexes()
{
    for (int i = 0; i < proxyIndexes.size(); ++i) {
        q.changePersistentIndex(proxyIndexes.at(i),
                                q.mapFromSource(layoutChangePersistentIndexes.at(i)));
    }

    layoutChangePersistentIndexes.clear();
    proxyIndexes.clear();
}

void WritableProxyModelPrivate::createProxyToSourceRowMap()
{
    if (!q.sourceModel())
        return;

    auto sourceModel = q.sourceModel();

    proxyToSourceRowMapping.clear();

    auto rowCount = q.rowCount();
    int sourceIter = 0;

    proxyToSourceRowMapping.reserve(rowCount);

    if (insertedRows.isEmpty() && removedRows.isEmpty()) {
        for (int i = 0; i < rowCount; ++i)
            proxyToSourceRowMapping.append(i);
        return;
    }

    QSet<int> removed;
    removed.reserve(removedRows.size());
    for (const auto& idx : std::as_const(removedRows)) {
        if (idx.isValid())
            removed.insert(idx.row());
    }

    for (int i = 0; i < rowCount; ++i) {
        if (insertedRows.contains(q.index(i, 0)))
        {
            proxyToSourceRowMapping.append(-1);
            continue;
        }

        while (removed.contains(sourceIter) && sourceIter < sourceModel->rowCount())
            ++sourceIter;

        proxyToSourceRowMapping.append(sourceIter);
        sourceIter++;
    }
}

bool WritableProxyModelPrivate::overridesRoles(const QModelIndex& sourceIndex, const QVector<int>& roles) const
{
    // no roles means that all of them might have changed
    if (roles.isEmpty())
        return false;

    const auto it = cache.constFind(sourceIndex);

    return it != cache.constEnd() && std::all_of(roles.begin(), roles.end(),
        [&it](int role) { return it->contains(role); });
}

void WritableProxyModelPrivate::WritableProxyModelPrivate::clear()
{
    cache.clear();
    removedRows.clear();
    insertedRows.clear();
    proxyToSourceRowMapping.clear();
}

void WritableProxyModelPrivate::clearInvalidatedCache()
{
    for (auto iter = removedRows.begin(); iter != removedRows.end();)
    {
        if (iter->isValid())
        {
            ++iter;
            continue;
        }

        iter = removedRows.erase(iter);
    }

    for (auto iter = cache.begin(); iter != cache.end();)
    {
        if (iter.key().isValid())
        {
            ++iter;
            continue;
        }

        iter = cache.erase(iter);
    }
}

int WritableProxyModelPrivate::countOffset() const
{
    return insertedRows.count() - removedRows.count();
}

void WritableProxyModelPrivate::moveFromCacheToInserted(const QModelIndex& sourceIndex)
{
    if (!q.sourceModel() || syncedRemovals)
        return;
    
    const auto editedValues = cache.take(sourceIndex);
    const auto keptIndex = q.mapFromSource(sourceIndex);

    //User updated this row, but removed it later
    if (!keptIndex.isValid())
        return;

    //User updated this row. Move it in inserted rows. We shouldn't delete it
    auto proxyIndex = insertedRows.insert(keptIndex, editedValues);
    // syncedRemovalsInitialized cannot be changed after this point
    syncedRemovalsInitialized = true;

    // itemData() is not suitable, by default it omits roles >= Qt::UserRole
    const auto roles = q.sourceModel()->roleNames().keys();
    for (int role : roles)
    {
        if (proxyIndex.value().contains(role))
            continue;

        proxyIndex.value()[role] = q.sourceModel()->data(sourceIndex, role);
    }

    // the inserted row replaces the source one, it cannot be counted twice until
    // it's removed from the source
    removedRows.insert(sourceIndex);
    proxyToSourceRowMapping[keptIndex.row()] = -1;
}

void WritableProxyModelPrivate::checkForDirtyRemoval(const QModelIndex& sourceIndex, const QVector<int>& roles)
{
    q.setDirty(!cache.isEmpty() || !insertedRows.isEmpty() || !removedRows.isEmpty());

    if (!q.sourceModel() || !q.dirty())
        return;

    auto sourceCount = q.sourceModel()->rowCount();
    auto proxyCount = q.rowCount();
    auto insertedRowsCount = insertedRows.size();

    if (sourceCount != proxyCount - insertedRowsCount)
        return;

    if (cache.contains(sourceIndex))
    {
        auto& cachedData = cache[sourceIndex];
        for (auto& role : roles)
        {
            if (cachedData.contains(role) && cachedData[role] == q.sourceModel()->data(sourceIndex, role))
                cachedData.remove(role);
        }

        if (cachedData.isEmpty()) {
            cache.remove(sourceIndex);
            q.setDirty(!cache.isEmpty() || !insertedRows.isEmpty() || !removedRows.isEmpty());
            return;
        }
    }
    
}

bool WritableProxyModelPrivate::isRoleKnown(int role) const
{
    if (knownRoles.contains(role))
        return true;

    // roles may be added without a reset (first insertion, ListModel)
    knownRoles = q.roleNames();
    return knownRoles.contains(role);
}

void WritableProxyModelPrivate::applyRoleNamesFix()
{
    if (!q.sourceModel())
        return;

    if (q.sourceModel()->rowCount() != 0)
        return;

    auto connectionPtr = new QMetaObject::Connection();
    *connectionPtr =
        QObject::connect(q.sourceModel(), &QAbstractItemModel::rowsInserted, &q, [this, connectionPtr]() {
            QObject::disconnect(*connectionPtr);
            q.resetInternalData();
            delete connectionPtr;
        });
}

QVector<QPair<int, int>> WritableProxyModelPrivate::sourceRowRangesBetween(int start, int end) const
{
    QVector<QPair<int, int>> result;
    int currentStart = -1;
    int currentEnd = -1;

    QHash<int, int> sourceToProxy;
    sourceToProxy.reserve(end - start + 1);
    for (int i = 0; i < proxyToSourceRowMapping.size(); ++i) {
        const auto sourceRow = proxyToSourceRowMapping[i];
        if (sourceRow >= start && sourceRow <= end)
            sourceToProxy.insert(sourceRow, i);
    }

    for (int i = start; i <= end; ++i)
    {
        auto proxyRow = sourceToProxy.value(i, -1);

        if (proxyRow == -1) //is removed
        {
            //first removed row is hit
            if (currentStart != -1)
            {
                result.append({ currentStart, currentEnd });
                currentStart = -1;
                currentEnd = -1;
            }
            continue;
        }

        if (currentStart == -1) //first row to be added to current range
        {
            currentStart = proxyRow;
            currentEnd = currentStart;
            continue;
        }

        if (currentEnd + 1 == proxyRow) //continue current range
        {
            currentEnd = proxyRow;
            continue;
        }

        result.append({ currentStart, currentEnd });
        currentStart = proxyRow;
        currentEnd = proxyRow;
    }

    if (currentStart != -1)
        result.append({ currentStart, currentEnd });

    return result;
}

bool WritableProxyModelPrivate::removeRows(int row, int count, const QModelIndex& parent)
{
    if (row < 0 || count < 1 || row + count > q.rowCount(parent))
        return false;

    q.beginRemoveRows(parent, row, row + count - 1);


    QVector<QPersistentModelIndex> populateRemovedRows;
    QVector<QModelIndex> removeFromInsertedRows;

    for (int i = row; i < row + count; ++i) {
        auto proxyIndex = q.index(i, 0, parent);
        auto sourceIndex = q.mapToSource(proxyIndex);
        if (sourceIndex.isValid())
            populateRemovedRows.push_back(sourceIndex);
        else
            removeFromInsertedRows.push_back(proxyIndex);
    }

    for (auto iter = removeFromInsertedRows.rbegin(); iter != removeFromInsertedRows.rend(); ++iter)
    {
        insertedRows.remove(*iter);
        adjustInsertedRowsBy(iter->row(), -1);
    }

    for (auto iter = populateRemovedRows.rbegin(); iter != populateRemovedRows.rend(); ++iter)
    {
         removedRows.insert(*iter);
         adjustInsertedRowsBy(sourceToProxyRow(iter->row()), -1);
    }

    createProxyToSourceRowMap();
    q.endRemoveRows();

    return true;
}

void WritableProxyModelPrivate::adjustInsertedRowsBy(int start, int offset)
{
    if (offset == 0)
        return;

    IndexedValues<QModelIndex> newInsertedRows;
    for (auto iter = insertedRows.begin(); iter != insertedRows.end(); ++iter)
    {
        auto key = iter.key();
        auto value = iter.value();
        if (key.row() >= start)
        {
            auto index = q.createIndex(key.row() + offset, 0);
            newInsertedRows.insert(index, value);
        }
        else
            newInsertedRows.insert(key, value);
    }
    insertedRows.swap(newInsertedRows);
}

void WritableProxyModelPrivate::alignInsertedRowsAtBeginning()
{
    auto indexes = insertedRows.keys();
    std::sort(indexes.begin(), indexes.end());

    IndexedValues<QModelIndex> newInsertedRows;
    newInsertedRows.reserve(indexes.size());

    for (int i = 0; i < indexes.size(); ++i)
        newInsertedRows.insert(q.createIndex(i, 0), insertedRows.value(indexes[i]));

    insertedRows.swap(newInsertedRows);
}

// Moves up rows inserted in the proxy which are out of range because there are
// less rows in the source. To be used within a layout change.
void WritableProxyModelPrivate::keepInsertedRowsInRange()
{
    auto indexes = insertedRows.keys();
    std::sort(indexes.rbegin(), indexes.rend());

    IndexedValues<QModelIndex> newInsertedRows;
    int lastFreeRow = q.rowCount() - 1;

    for (const auto& from : std::as_const(indexes)) {
        const auto to = q.createIndex(std::min(from.row(), lastFreeRow), 0);
        lastFreeRow = to.row() - 1;

        newInsertedRows.insert(to, insertedRows.value(from));
        q.changePersistentIndex(from, to);
    }

    insertedRows.swap(newInsertedRows);
}

WritableProxyModel::WritableProxyModel(QObject* parent)
    : QAbstractProxyModel(parent)
    , d(new WritableProxyModelPrivate(*this))
{
#ifdef QT_DEBUG
    // Enable the model tester on debug builds to catch any model errors
    new QAbstractItemModelTester(this, QAbstractItemModelTester::FailureReportingMode::Warning, this);
#endif
}

WritableProxyModel::~WritableProxyModel() = default;

QVariantMap WritableProxyModel::toVariantMap() const
{
    QVariantMap result;
    int rowCount = this->rowCount();
    for (int row = 0; row < rowCount; ++row)
    {
        auto index = this->index(row, 0);
        auto data = itemData(index);
        QVariantMap rowMap;
        for (auto it = data.begin(); it != data.end(); ++it)
            rowMap[QString::number(it.key())] = it.value();
        result[QString::number(row)] = rowMap;
    }

    return result;
}

QVariantList WritableProxyModel::getInsertedItems() const
{
    if (!d->dirty || !sourceModel())
        return {};

    QVariantList result;
    const auto rNames = roleNames();

    for (auto iter = d->insertedRows.begin(); iter != d->insertedRows.end(); ++iter)
    {
        auto index = iter.key();
        if (!index.isValid())
            continue;
            
        auto data = iter.value();
        QVariantMap rowMap;
        for (auto it = data.begin(); it != data.end(); ++it)
            rowMap[rNames[it.key()]] = it.value();
        result.append(rowMap);
    }

    return result;
}

QVariantList WritableProxyModel::getEditedItems() const
{
    if (!d->dirty || !sourceModel())
        return {};
    
    QVariantList result;
    const auto rNames = roleNames();

    for (auto iter = d->cache.begin(); iter != d->cache.end(); ++iter)
    {
        // invalid also for rows removed in the proxy after editing
        const auto index = mapFromSource(iter.key());
        if (!index.isValid())
            continue;

        auto data = itemData(index);
        QVariantMap rowMap;
        for (auto it = data.begin(); it != data.end(); ++it)
            rowMap[rNames[it.key()]] = it.value();
        result.append(rowMap);
    }

    return result;
}

QVariantList WritableProxyModel::getRemovedItems() const
{
    if (!d->dirty || !sourceModel())
        return {};

    QVariantList result;

    for (auto iter = d->removedRows.begin(); iter != d->removedRows.end(); ++iter)
    {
        if (!iter->isValid())
            continue;

        QVariantMap rowMap;
        auto roleNames = this->roleNames();
        for (auto it = roleNames.begin(); it != roleNames.end(); ++it)
            rowMap[it.value()] = sourceModel()->data(*iter, it.key());
        result.append(rowMap);
    }

    return result;
}

bool WritableProxyModel::insert(int at, const QVariantMap& data)
{
    if(!sourceModel())
        return false;

    auto rowCount = this->rowCount();

    if (at < 0 || at > rowCount)
        return false;

    beginInsertRows({}, at, at);

    auto roleNames = this->roleNames();
    QMap<int/*role*/, QVariant/*value*/> rowMap;
    
    for (auto it = data.begin(); it != data.end(); ++it)
    {
        auto role = roleNames.key(it.key().toUtf8(), -1);
        if (role == -1)
            continue;

        rowMap.insert(role, it.value());
    }

    d->adjustInsertedRowsBy(at, 1);

    auto index = createIndex(at, 0);
    d->insertedRows.insert(index, rowMap);

    d->createProxyToSourceRowMap();

    endInsertRows();

    setDirty(true);

    return true;
}

bool WritableProxyModel::append(const QVariantMap& data)
{
    return insert(rowCount(), data);
}

bool WritableProxyModel::remove(int at)
{
    if (at < 0 || at >= rowCount())
        return false;

    return removeRows(at, 1);
}

QVariantMap WritableProxyModel::get(int at) const
{
    if (at < 0 || at >= rowCount())
        return {};

    auto index = this->index(at, 0);
    auto data = this->itemData(index);
    auto roleNames = this->roleNames();
    QVariantMap rowMap;
    for (auto it = data.begin(); it != data.end(); ++it)
    {
        auto roleName = roleNames[it.key()];
        rowMap[roleName] = it.value();
    }
    return rowMap;
}

bool WritableProxyModel::set(int at, const QVariantMap& data)
{
    if (at < 0 || at >= rowCount())
        return false;

    auto index = this->index(at, 0);
    QMap<int, QVariant> itemData;
    auto roleNames = this->roleNames();

    for (auto it = data.begin(); it != data.end(); ++it)
    {
        auto role = roleNames.key(it.key().toUtf8(), -1);
        itemData[role] = it.value();
    }

    return setItemData(index, itemData);
}

/*!
    \qmlproperty bool WritableProxyModel::dirty

    Indicates if the proxy was modified.
*/
bool WritableProxyModel::dirty() const
{
    return d->dirty;
}

void WritableProxyModel::setDirty(bool flag)
{
    if (d->dirty == flag)
        return;

    d->dirty = flag;
    emit dirtyChanged();
}

/*!
    \qmlproperty bool WritableProxyModel::syncedRemovals

    If true, the removals are synced with the source model. Removing an edited
    item from source will also remove it from proxy. If false, eemoving an
    edited item from source will not remove it from proxy. It will become a
    newly inserted row
*/
bool WritableProxyModel::syncedRemovals() const
{
    return d->syncedRemovals;
}

void WritableProxyModel::setSyncedRemovals(bool syncedRemovals)
{
    if (d->syncedRemovalsInitialized)
    {
        qWarning() << "WritableProxyModel: syncedRemovals cannot be updated after it has been initialized";
        return;
    }

    if (syncedRemovals == d->syncedRemovals)
        return;

    d->syncedRemovals = syncedRemovals;
    d->syncedRemovalsInitialized = true;
    emit syncedRemovalsChanged();
}

void WritableProxyModel::setSourceModel(QAbstractItemModel* sourceModel)
{
    if (sourceModel == QAbstractProxyModel::sourceModel())
        return;

    beginResetModel();

    d->clear();
    d->knownRoles.clear();

    if (QAbstractProxyModel::sourceModel())
        disconnect(QAbstractProxyModel::sourceModel(), nullptr, this, nullptr);

    setDirty(false);
    QAbstractProxyModel::setSourceModel(sourceModel);

    if (!sourceModel)
    {
        endResetModel();
        return;
    }

    d->applyRoleNamesFix();

    d->createProxyToSourceRowMap();
    connect(sourceModel, &QAbstractItemModel::dataChanged, this, &WritableProxyModel::onSourceDataChanged);
    connect(sourceModel, &QAbstractItemModel::rowsAboutToBeInserted, this, &WritableProxyModel::onRowsAboutToBeInserted);
    connect(sourceModel, &QAbstractItemModel::rowsInserted, this, &WritableProxyModel::onRowsInserted);
    connect(sourceModel, &QAbstractItemModel::rowsAboutToBeRemoved, this, &WritableProxyModel::onRowsAboutToBeRemoved);
    connect(sourceModel, &QAbstractItemModel::rowsRemoved, this, &WritableProxyModel::onRowsRemoved);
    connect(sourceModel, &QAbstractItemModel::modelAboutToBeReset, this, &WritableProxyModel::onModelAboutToBeReset);
    connect(sourceModel, &QAbstractItemModel::modelReset, this, &WritableProxyModel::onModelReset);
    connect(sourceModel, &QAbstractItemModel::rowsAboutToBeMoved, this, &WritableProxyModel::onRowsAboutToBeMoved);
    connect(sourceModel, &QAbstractItemModel::rowsMoved, this, &WritableProxyModel::onRowsMoved);
    connect(sourceModel, &QAbstractItemModel::layoutAboutToBeChanged, this, &WritableProxyModel::onLayoutAboutToBeChanged);
    connect(sourceModel, &QAbstractItemModel::layoutChanged, this, &WritableProxyModel::onLayoutChanged);

    // Other users of that model may not know yet that it's destroyed, notifying
    // immediately may lead to accessing it via them.
    connect(sourceModel, &QObject::destroyed, this, [this] {
        // replaced in the meantime
        if (this->sourceModel() != nullptr)
            return;

        beginResetModel();
        d->clear();
        d->knownRoles.clear();
        setDirty(false);
        endResetModel();
    }, Qt::QueuedConnection);

    endResetModel();
}

int WritableProxyModel::columnCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0; //no children

    return 1;
}

int WritableProxyModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0; //no children

    if (!sourceModel())
        return 0;

    return sourceModel()->rowCount(parent) + d->countOffset();
}

QModelIndex WritableProxyModel::index(int row, int column, const QModelIndex& parent) const
{
    if (parent.isValid())
        return {}; //no children

    if (row < 0 || column < 0 || row >= rowCount(parent) || column >= columnCount(parent))
        return {};

    return createIndex(row, column);
}

QModelIndex WritableProxyModel::sibling(int row, int column, const QModelIndex& idx) const
{
    if (!idx.isValid())
        return {};

    if (row < 0 || column < 0 || row >= rowCount(idx.parent()) || column >= columnCount(idx.parent()))
        return {};

    return createIndex(row, column);
}

QModelIndex WritableProxyModel::parent(const QModelIndex& /*child*/) const
{
    //no children. List models only
    return {};
}

QModelIndex WritableProxyModel::mapToSource(const QModelIndex& proxyIndex) const
{
    if (!sourceModel())
        return {};

    if (!proxyIndex.isValid())
        return {};

    if (auto row = d->proxyToSourceRow(proxyIndex.row()); row >= 0)
        return sourceModel()->index(row, proxyIndex.column());

    return {};
}

QModelIndex WritableProxyModel::mapFromSource(const QModelIndex& sourceIndex) const
{
    if (!sourceIndex.isValid())
        return {};

    if (auto row = d->sourceToProxyRow(sourceIndex.row()); row >= 0)
        return index(row, sourceIndex.column());

    return {};
}

bool WritableProxyModel::hasChildren(const QModelIndex& parent) const
{
    if (parent.isValid())
        return false; //no children

    if (!sourceModel())
        return false;

    return rowCount(parent) > 0;
}

void WritableProxyModel::revert()
{
    beginResetModel();
    d->clear();
    d->createProxyToSourceRowMap();
    setDirty(false);
    endResetModel();
}


QVariant WritableProxyModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid())
        return {};

    if (!sourceModel())
        return {};

    if (!d->isRoleKnown(role))
        return {};

    bool found = false;
    auto data = d->data(index, role, found);

    if (found)
        return data;

    return QAbstractProxyModel::data(index, role);
}

bool WritableProxyModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    if (!sourceModel())
        return false;

    if (!index.isValid())
        return false;

    d->setData(index, value, role);

    setDirty(true);

    emit dataChanged(index, index, { role });
    return true;
}

QMap<int, QVariant> WritableProxyModel::itemData(const QModelIndex& index) const
{
    if (!index.isValid())
        return {};

    QMap<int, QVariant> result;
    
    auto keysList = roleNames().keys();
    for (auto& role : keysList)
    {
        auto data = this->data(index, role);
        result[role] = data;
    }
    
    return result;
}

bool WritableProxyModel::setItemData(const QModelIndex& index, const QMap<int, QVariant>& roles)
{
    if (!index.isValid())
        return false;

    if (itemData(index) == roles)
        return false;

    for (auto it = roles.begin(); it != roles.end(); ++it)
        setData(index, it.value(), it.key());
    
    return true;
}

bool WritableProxyModel::removeRows(int row, int count, const QModelIndex& parent)
{
    if (!d->removeRows(row, count, parent))
        return false;

    d->checkForDirtyRemoval({}, {});
    return true;
}

bool WritableProxyModel::insertRows(int row, int count, const QModelIndex& parent)
{
    if (!sourceModel())
        return false;

    if (row < 0 || count < 1 || row > rowCount(parent))
        return false;

    beginInsertRows(parent, row, row + count - 1);
    d->adjustInsertedRowsBy(row, count);

    for (int i = row; i < row + count; ++i)
    {
        auto index = createIndex(i, 0);
        d->insertedRows.insert(index, {});
    }

    d->createProxyToSourceRowMap();
    endInsertRows();
    setDirty(true);
    return true;
}

void WritableProxyModel::onSourceDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QVector<int>& roles)
{
    if (!sourceModel())
        return;

    if (!topLeft.isValid() || !bottomRight.isValid() || topLeft.parent().isValid())
        return;

    if (!dirty())
    {
        auto begin = mapFromSource(topLeft);
        auto end = mapFromSource(bottomRight);
        emit dataChanged(begin, end, roles);
        return;
    }

    // rows of the proxy, those inserted or overridden there are omitted
    QVector<QPair<int, int>> changedRanges;

    for (int row = 0; row < d->proxyToSourceRowMapping.size(); ++row)
    {
        const auto sourceRow = d->proxyToSourceRowMapping[row];

        if (sourceRow < topLeft.row() || sourceRow > bottomRight.row())
            continue;

        if (d->overridesRoles(sourceModel()->index(sourceRow, 0), roles))
            continue;

        if (!changedRanges.isEmpty() && changedRanges.last().second == row - 1)
            changedRanges.last().second = row;
        else
            changedRanges.append({ row, row });
    }

    for (int row = topLeft.row(); row <= bottomRight.row(); ++row)
        d->checkForDirtyRemoval(sourceModel()->index(row, 0), roles);

    for (const auto& range : std::as_const(changedRanges))
        emit dataChanged(index(range.first, 0), index(range.second, 0), roles);
}

void WritableProxyModel::onRowsAboutToBeInserted(const QModelIndex& parent, int start, int end)
{
    if (!sourceModel())
        return;

    if (parent.isValid())
        return;

    if (!dirty())
    {
        beginInsertRows({}, start, end);
        return;
    }

    auto count = end - start + 1;
    auto sourceRowRanges = d->sourceRowRangesBetween(start, qMax(end, sourceModel()->rowCount()));
    if (sourceRowRanges.isEmpty())
    {
        //append
        beginInsertRows({}, rowCount(), rowCount() + end - start);
        return;
    }

    beginInsertRows({}, sourceRowRanges.first().first, sourceRowRanges.first().first + end - start);
    d->adjustInsertedRowsBy(sourceRowRanges.first().second, count);
}

void WritableProxyModel::onRowsInserted(const QModelIndex& parent, int first, int last)
{
    if (!sourceModel())
        return;

    if (parent.isValid())
        return;

    d->createProxyToSourceRowMap();
    endInsertRows();

    if (!sourceModel())
        return;

    int rowToRemove = first;
    for (int row = first; row <= last; ++row)
    {
        if (d->insertedRows.contains(index(rowToRemove, 0)))
        {
            auto insertedRowIndex = index(rowToRemove, 0);
            auto sourceRowIndex = index(d->sourceToProxyRow(row), 0);

            if (itemData(insertedRowIndex) == itemData(sourceRowIndex))
            {
                //rowToRemove remains in place if the proxy row is removed
                d->removeRows(rowToRemove, 1, {});
                d->checkForDirtyRemoval({}, {});
                continue;
            }
            rowToRemove++;
        }
    }
}

void WritableProxyModel::onRowsAboutToBeRemoved(const QModelIndex& parent, int start, int end)
{
    if (!sourceModel())
        return;

    if (parent.isValid())
        return;

    for (int row = start; row <= end; ++row)
    {
        auto sourceIndex = sourceModel()->index(row, 0);

        if (d->cache.contains(sourceIndex))
            d->moveFromCacheToInserted(sourceIndex);
    }

    // starting from the end, to not change positions of the remaining ranges
    const auto sourceRemoveRanges = d->sourceRowRangesBetween(start, end);
    for (auto iter = sourceRemoveRanges.rbegin(); iter != sourceRemoveRanges.rend(); ++iter)
    {
        auto proxyStart = iter->first;
        auto proxyEnd = iter->second;
        if (proxyStart == -1 || proxyEnd == -1)
            continue;

        d->removeRows(proxyStart, proxyEnd - proxyStart + 1);
    }
}

void WritableProxyModel::onRowsRemoved(const QModelIndex& parent, int /*first*/, int /*last*/)
{
    if (parent.isValid())
        return;

    d->clearInvalidatedCache();
    d->createProxyToSourceRowMap();
    d->checkForDirtyRemoval({}, {});
}

void WritableProxyModel::onModelAboutToBeReset()
{
    beginResetModel();
    if (d->syncedRemovals)
    {
        d->clear();
        return;
    }

    // iterating over a copy because rows are taken from the cache
    const auto editedRows = d->cache.keys();
    for (const auto& sourceIndex : editedRows)
        d->moveFromCacheToInserted(sourceIndex);

    d->alignInsertedRowsAtBeginning();
}

void WritableProxyModel::onModelReset()
{
    d->knownRoles.clear();
    d->clearInvalidatedCache();
    d->createProxyToSourceRowMap();
    resetInternalData();
    d->checkForDirtyRemoval({}, {});
    endResetModel();
}


void WritableProxyModel::onRowsAboutToBeMoved(const QModelIndex &sourceParent, int /*sourceStart*/, int /*sourceEnd*/, const QModelIndex &destinationParent, int /*destinationRow*/)
{
    if(sourceParent.isValid() || destinationParent.isValid())
        return;

    emit layoutAboutToBeChanged();

    d->storePersitentIndexes();
}

void WritableProxyModel::onRowsMoved(const QModelIndex& sourceParent, int /*sourceStart*/, int /*sourceEnd*/, const QModelIndex& destinationParent, int /*destinationRow*/)
{
    if(sourceParent.isValid() || destinationParent.isValid())
        return;

    d->createProxyToSourceRowMap();
    d->updatePersistentIndexes();

    emit layoutChanged();
}

void WritableProxyModel::onLayoutAboutToBeChanged(const QList<QPersistentModelIndex>& sourceParents, QAbstractItemModel::LayoutChangeHint hint)
{
    if (!affectsTopLevel(sourceParents))
        return;

    emit layoutAboutToBeChanged({}, hint);

    d->storePersitentIndexes();
}

void WritableProxyModel::onLayoutChanged(const QList<QPersistentModelIndex>& sourceParents, QAbstractItemModel::LayoutChangeHint hint)
{
    if (!affectsTopLevel(sourceParents))
        return;

    // Some models, e.g. SortFilterProxyModel, remove rows within a layout change
    d->clearInvalidatedCache();
    d->keepInsertedRowsInRange();
    d->createProxyToSourceRowMap();
    d->updatePersistentIndexes();

    emit layoutChanged({}, hint);

    d->checkForDirtyRemoval({}, {});
}

} // namespace qtmt
