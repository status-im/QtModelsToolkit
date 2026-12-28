#include "qtmodelstoolkit/modelentry.h"

#include "qtmodelstoolkit/snapshotmodel.h"
#include "qtmodelstoolkit/snapshotobject.h"

#include <QDebug>

namespace qtmt {

/*!
    \qmltype ModelEntry
    \inherits QObject
    \inqmlmodule QtModelsToolkit
    \ingroup Utilities
    \brief Utility allowing handy binding to a single row from a model.

    In opposition to accessing model data via methods like \c ListModel::get
    or \c QAbstractItemModel::data, \l ModelEntry gives ability to conveniently
    bind to the pointed element.
*/
ModelEntry::ModelEntry(QObject* parent)
    : QObject(parent)

#if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0)
    , m_item(QQmlPropertyMap::create(this))
#else
    , m_item(new QQmlPropertyMap(this))
#endif
{ }

/*!
    \qmlproperty any ModelEntry::item

    The item found in the source model
*/
QQmlPropertyMap* ModelEntry::item() const
{
    return m_item.data();
}

/*!
    \qmlproperty any ModelEntry::sourceModel

    The source model to get the item from. When the model is destroyed, the
    property is set to null and the item is cleared, even if it's cached. It
    happens asynchronously, after returning to the event loop.
*/
QAbstractItemModel* ModelEntry::sourceModel() const
{
    return m_sourceModel.data();
}

/*!
    \qmlproperty string ModelEntry::key

    The key role used to search for the item.
*/
QString ModelEntry::key() const
{
    return m_key;
}

/*!
    \qmlproperty any ModelEntry::value

    The value role used to cache the item.
*/
QVariant ModelEntry::value() const
{
    return m_value;
}

/*!
    \qmlproperty bool ModelEntry::available

    Determines whether the item is available.
*/
bool ModelEntry::available() const
{
    return m_available;
}

/*!
    \qmlproperty list<string> ModelEntry::roles

    Holds the roles of the item.
*/
const QStringList& ModelEntry::roles() const
{
    return m_roles;
}

/*!
    \qmlproperty int ModelEntry::row

    The row of the item in the source model, -1 if not available or removed.
*/
int ModelEntry::row() const
{
    return m_row;
}

/*!
    \qmlproperty bool ModelEntry::cacheOnRemoval

    Determines whether to cache the item when it is removed from the model.
    If true, the item will be cached and available until another source model,
    key or value is used or the cacheOnRemoval is set to false.
*/
bool ModelEntry::cacheOnRemoval() const
{
    return m_cacheOnRemoval;
}

/*!
    \qmlproperty bool ModelEntry::itemRemovedFromModel

    Determines whether the item was removed from the model. This flag is only
    set when cacheOnRemoval is true.
*/
bool ModelEntry::itemRemovedFromModel() const
{
    return m_itemRemovedFromModel;
}

void ModelEntry::setSourceModel(QAbstractItemModel* sourceModel)
{
    if(m_sourceModel == sourceModel) return;

    if(m_sourceModel)
    {
        disconnect(m_sourceModel, nullptr, this, nullptr);
    }
    m_sourceModel = sourceModel;

    resetCachedItem();
    resetIndex();

    if(!m_sourceModel)
    {
        emit sourceModelChanged();
        return;
    }

    connect(m_sourceModel, &QAbstractItemModel::modelAboutToBeReset, this, &ModelEntry::onModelAboutToBeReset);
    connect(m_sourceModel, &QAbstractItemModel::modelReset, this, &ModelEntry::findOrDropItem);
    connect(m_sourceModel, &QAbstractItemModel::rowsInserted, this,
            [this](const QModelIndex& parent, int first, int last) {
        if(parent.isValid()) return;

        if(m_index.isValid())
            setRow(m_index.row());
        else
            setIndex(findIndexInRange(first, last + 1));
    });
    connect(m_sourceModel, &QAbstractItemModel::rowsMoved, this,
            [this](const QModelIndex& sourceParent, int, int, const QModelIndex& destinationParent) {
        if(sourceParent.isValid() != destinationParent.isValid())
            qWarning() << "ModelEntry: moving rows between the top level and nested levels of the source model "
                          "is not supported.";

        setRow(m_index.row());
    });
    connect(m_sourceModel, &QAbstractItemModel::rowsRemoved, this, [this]() {
        setRow(m_index.row());

        // the key may be present in another row
        if(m_trackedRowRemoved)
        {
            m_trackedRowRemoved = false;
            resetIndex();
        }
    });
    connect(m_sourceModel,
            &QAbstractItemModel::rowsAboutToBeRemoved,
            this,
            [this](const QModelIndex& parent, int first, int last) {
                if(!m_index.isValid() || parent.isValid()) return;

                if(m_index.row() < first || m_index.row() > last) return;

                m_trackedRowRemoved = true;

                if(m_cacheOnRemoval)
                {
                    takeSnapshots();
                    cacheItem();
                    return;
                }
                setAvailable(false);
                setIndex({});
            });
    connect(m_sourceModel,
            &QAbstractItemModel::dataChanged,
            this,
            [this](const QModelIndex& topLeft, const QModelIndex& bottomRight, const auto& roles) {

                if(topLeft.parent().isValid())
                    return;

                // the tracked row is not affected
                if(m_index.isValid() && (m_index.row() < topLeft.row() || m_index.row() > bottomRight.row()))
                    return;

                auto keysForRole = m_sourceModel->roleNames().keys(m_key.toUtf8());

                if (keysForRole.isEmpty())
                    return;

                auto keyRole = keysForRole.first();

                if(!m_index.isValid())
                {
                    if(!roles.empty() && !roles.contains(keyRole))
                        return;

                    auto index = findIndexInRange(topLeft.row(), bottomRight.row() + 1);
                    setIndex(index);
                    return;
                }

                if(m_index.data(keyRole) != m_value)
                {
                    // the key may be present in another row now
                    resetIndex();
                    return;
                }

                updateItem(roles);
            });
    connect(m_sourceModel, &QAbstractItemModel::layoutChanged, this, [this]() {
        // Some models, e.g. SortFilterProxyModel, add or remove rows this way
        if(m_index.isValid())
            setRow(m_index.row());
        else
            findOrDropItem();
    });
    connect(m_sourceModel, &QObject::destroyed, this, &ModelEntry::onSourceModelDestroyed, Qt::QueuedConnection);

    emit sourceModelChanged();
}

void ModelEntry::setKey(const QString& key)
{
    if(m_key == key) return;

    m_key = key;
    findOtherItem();
    emit keyChanged();
}

void ModelEntry::setValue(const QVariant& value)
{
    if(m_value == value) return;

    m_value = value;
    findOtherItem();
    emit valueChanged();
}

void ModelEntry::setIndex(const QModelIndex& index)
{
    if(m_index == index) return;

    m_index = index;

    setRow(m_index.row());
    tryItemResetOrUpdate();
}

void ModelEntry::setAvailable(bool available)
{
    if(available == m_available) return;

    m_available = available;
    emit availableChanged();
}

void ModelEntry::setRoles(const QStringList& roles)
{
    if(m_roles.size() == roles.size() && !m_roles.empty() &&
       std::all_of(roles.begin(), roles.end(), [this](const QString& role) { return m_roles.contains(role); }))
        return;

    m_roles = roles;
    emit rolesChanged();
}

void ModelEntry::setRow(int row)
{
    if(m_row == row) return;

    m_row = row;
    emit rowChanged();
}

void ModelEntry::setCacheOnRemoval(bool cacheOnRemoval)
{
    if(m_cacheOnRemoval == cacheOnRemoval) return;

    resetCachedItem();

    m_cacheOnRemoval = cacheOnRemoval;
    emit cacheOnRemovalChanged();
}

void ModelEntry::setItemRemovedFromModel(bool itemRemovedFromModel)
{
    if(m_itemRemovedFromModel == itemRemovedFromModel) return;

    m_itemRemovedFromModel = itemRemovedFromModel;
    emit itemRemovedFromModelChanged();
}

QModelIndex ModelEntry::findIndexInRange(int start, int end) const
{
    if(!m_sourceModel || m_key.isEmpty()) return {};

    auto keysForRole = m_sourceModel->roleNames().keys(m_key.toUtf8());

    // no matching roles found
    if(keysForRole.isEmpty()) return {};

    for(int i = start; i < end; i++)
    {
        auto index = m_sourceModel->index(i, 0);
        auto data = index.data(keysForRole.first());
        if(data == m_value) return index;
    }

    return {};
}

void ModelEntry::resetIndex()
{
    auto index = QModelIndex();
    if(m_sourceModel) index = findIndexInRange(0, m_sourceModel->rowCount());

    setIndex(index);
}

void ModelEntry::tryItemResetOrUpdate()
{
    if(!m_index.isValid() || !itemHasCorrectRoles())
    {
        resetItem();
        return;
    }

    updateItem();
    setRoles(m_item->keys());
    setAvailable(true);
}

void ModelEntry::resetItem()
{
    // Signal order is important here
    if(!m_index.isValid())
    {
        setAvailable(false);
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0)
    m_item.reset(QQmlPropertyMap::create());
#else
    m_item.reset(new QQmlPropertyMap());
#endif

    fillItem();

    if(!m_index.isValid())
    {
        setRoles(m_item->keys());
    }

    emit itemChanged();

    if(m_index.isValid())
    {
        setRoles(m_item->keys());
        setAvailable(true);
        setItemRemovedFromModel(false);
    }
}

void ModelEntry::updateItem(const QVector<int>& roles)
{
    const auto updatedRoles = fillItem(roles);
    notifyItemChanges(updatedRoles);

    setItemRemovedFromModel(false);
}

QStringList ModelEntry::fillItem(const QVector<int>& roles)
{
    if(!m_index.isValid() || !m_sourceModel) return {};

    QStringList filledRoles;
    QVariantHash values;
    const auto roleNames = m_sourceModel->roleNames();
    const auto& rolesRef = roles.isEmpty() ? roleNames.keys().toVector() : roles;

    for(auto role : rolesRef)
    {
        auto roleName = roleNames.value(role);
        auto roleValue = m_index.data(role);

        if(roleValue == m_item->value(roleName)) continue;

        filledRoles.append(roleName);
        values.insert(roleName, roleValue);
    }

    // Every new key inserted separately rebuilds the meta-object of the map. In
    // a bulk insertion a single name which is not allowed, e.g. "keys", makes
    // all values rejected, so it's used only when it can be easily detected.
    if(m_item->isEmpty())
    {
        m_item->insert(values);
        if(!m_item->isEmpty()) return filledRoles;
    }

    for(auto it = values.cbegin(); it != values.cend(); ++it)
        m_item->insert(it.key(), it.value());

    return filledRoles;
}

void ModelEntry::notifyItemChanges(const QStringList& roles)
{
    if (roles.contains(m_key))
    {
        emit itemChanged();
        return;
    }

    for(const auto& role : roles)
    {
        auto value = m_item->value(role);
        emit m_item->valueChanged(role, value);
    }
}

bool ModelEntry::itemHasCorrectRoles() const
{
    if(!m_sourceModel || !m_item) return false;

    auto itemKeys = m_item->keys();
    auto modelRoles = m_sourceModel->roleNames().values();

    return std::all_of(modelRoles.cbegin(),
                       modelRoles.cend(),
                       [itemKeys](const QByteArray& role) { return itemKeys.contains(role); }) &&
           itemKeys.size() == modelRoles.size();
}

void ModelEntry::onModelAboutToBeReset()
{
    // After the reset it's too late, objects held by the item may be already
    // deleted.
    if(m_cacheOnRemoval && m_index.isValid()) takeSnapshots();
}

// To be called when the tracked row is not known anymore, or was not found yet
void ModelEntry::findOrDropItem()
{
    const bool hadItem = m_available && !m_itemRemovedFromModel;

    resetIndex();

    if(hadItem && !m_index.isValid())
    {
        if(m_snapshotsOwner)
        {
            cacheItem();
        }
        else
        {
            setRow(-1);
            resetItem();
        }
    }

    m_snapshots.clear();
    m_snapshotsOwner.reset();
}

// Called via queued connection. Other users of that model may not know yet that
// it's destroyed, notifying immediately may lead to accessing it via them.
void ModelEntry::onSourceModelDestroyed()
{
    // replaced in the meantime
    if(m_sourceModel) return;

    resetCachedItem();
    findOrDropItem();

    emit sourceModelChanged();
}

void ModelEntry::takeSnapshots()
{
    m_snapshots.clear();
    m_snapshotsOwner.reset(new QObject);

    for(const auto& role : std::as_const(m_roles))
    {
        auto roleNames = m_sourceModel->roleNames().keys(role.toUtf8());
        if (roleNames.isEmpty()) continue;

        auto roleName = roleNames.first();
        auto roleValue = m_index.data(roleName);

        // Note: relying on QVariant::canConvert is not possible in this case
        // because of https://bugreports.qt.io/browse/QTBUG-135619
        const QObject* obj = roleValue.value<QObject*>();

        if(!obj)
            continue;

        if(auto model = qobject_cast<const QAbstractItemModel*>(obj))
        {
            m_snapshots.insert(role, QVariant::fromValue(new SnapshotModel(
                                         *model, true, m_snapshotsOwner.get())));
        }
        else
        {
            const auto snapshot = new SnapshotObject(obj, m_snapshotsOwner.get());
            m_snapshots.insert(role, QVariant::fromValue(snapshot->snapshot()));
        }
    }
}

void ModelEntry::cacheItem()
{
    for(auto it = m_snapshots.cbegin(); it != m_snapshots.cend(); ++it)
        m_item->insert(it.key(), it.value());

    m_snapshots.clear();
    m_snapshotsOwner.release()->setParent(m_item.data());

    setItemRemovedFromModel(true);
    setRow(-1);
}

// To be called when the item is defined by other key or value
void ModelEntry::findOtherItem()
{
    // The cached item is not the requested one anymore
    if(m_itemRemovedFromModel)
        resetCachedItem();
    else
        resetIndex();
}

void ModelEntry::resetCachedItem()
{
    if(!m_cacheOnRemoval || !m_itemRemovedFromModel) return;

    resetIndex();
    tryItemResetOrUpdate();
    setItemRemovedFromModel(false);
}

} // namespace qtmt
