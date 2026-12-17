#include "qtmodelstoolkit/leftjoinmodel.h"

#include <QDebug>
#include <QVariant>

#include <algorithm>
#include <utility>

#include <QHash>
#include <QMetaType>
#include <QSet>

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
using qhash_result_t = uint;
inline QMetaType::Type typeId(const QVariant &v) {
    return static_cast<QMetaType::Type>(v.type());
}
#else
using qhash_result_t = size_t;
inline QMetaType::Type typeId(const QVariant &v) {
    return static_cast<QMetaType::Type>(v.typeId());
}
#endif

// for QHash and QSet to work with QVariant as a key.
inline qhash_result_t qHash(const QVariant &v, qhash_result_t seed = 0)
{
    if (!v.isValid())
        return seed;

    switch (typeId(v)) {
        case QMetaType::Int:
            return ::qHash(v.toInt(), seed);
        case QMetaType::UInt:
            return ::qHash(v.toUInt(), seed);
        case QMetaType::LongLong:
            return ::qHash(v.toLongLong(), seed);
        case QMetaType::ULongLong:
            return ::qHash(v.toULongLong(), seed);
        case QMetaType::QString:
            return ::qHash(v.toString(), seed);
        default:
            // Fallback for other types, assuming they can be converted to a string representation.
            return ::qHash(v.toString(), seed);
    }
}

namespace qtmt {

namespace {

/*
    Returns key in the form used for hash based lookup or invalid QVariant if such
    lookup is not possible. Integers are unified because the same values of
    different types are equal but have different hashes.
*/
QVariant toIndexKey(const QVariant& key)
{
    switch (typeId(key)) {
        case QMetaType::QString:
            return key;
        case QMetaType::Int:
        case QMetaType::LongLong:
            return key.toLongLong();
        case QMetaType::UInt:
        case QMetaType::ULongLong:
            return key.toULongLong();
        default:
            return {};
    }
}

} // unnamed namespace

/*!
    \qmltype LeftJoinModel
    \inherits QAbstractListModel
    \inqmlmodule QtModelsToolkit
    \ingroup ProxyModels
    \brief Proxy model joining two models in a SQL LEFT JOIN fasion.

    It allows joining two models similarly as two tables can be joined in SQL
    using LEFT JOIN operation. Established join is fully dynamic - all changes
    in source models are reflected in the output model.
*/
LeftJoinModel::LeftJoinModel(QObject* parent)
    : QAbstractListModel{parent}
{
}

void LeftJoinModel::initializeIfReady(bool reset)
{
    if (m_leftModel && m_rightModel && !m_joinRole.isEmpty()
            && !m_leftModel->roleNames().empty()
            && !m_rightModel->roleNames().empty())
        initialize(reset);
}

void LeftJoinModel::initialize(bool reset)
{
    auto leftRoleNames = m_leftModel->roleNames();
    auto rightRoleNames = m_rightModel->roleNames();

    auto leftNames = leftRoleNames.values();
    QByteArrayList rightNames;

    if (m_rolesToJoin.empty()) {
        rightNames = rightRoleNames.values();
    } else {
        QHash<int, QByteArray> tmpRightRoleNames;

        auto rolesToJoin = m_rolesToJoin;

        if (rolesToJoin.indexOf(m_joinRole) == -1)
            rolesToJoin << m_joinRole;

        for (auto& roleName : std::as_const(rolesToJoin)) {
            auto name = roleName.toUtf8();
            auto roles = rightRoleNames.keys(name);

            if (roles.empty()) {
                qWarning().noquote()
                        << QStringLiteral("Role to join %1 not found in the right model!")
                           .arg(roleName);
                return;
            }

            rightNames << name;
            tmpRightRoleNames.insert(roles.front(), name);
        }

        rightRoleNames = tmpRightRoleNames;
    }

    QSet<QByteArray> leftNamesSet(leftNames.cbegin(), leftNames.cend());
    QSet<QByteArray> rightNamesSet(rightNames.cbegin(), rightNames.cend());

    if (leftNames.size() != leftNamesSet.size()
            || rightNames.size() != rightNamesSet.size()) {
        qWarning() << "Each of the source models must have unique role names!";
        return;
    }

    auto namesIntersection = leftNamesSet.intersect(rightNamesSet);
    auto hasCommonJoinRole = namesIntersection.remove(m_joinRole.toUtf8());

    if (!hasCommonJoinRole) {
        qWarning().noquote() << QString("Both left and right models have to "
                                        "contain join role %1!").arg(m_joinRole);
        return;
    }

    if (!namesIntersection.isEmpty()) {
        qWarning().nospace() << "Source models contain conflicting model names: "
                             << QList(namesIntersection.cbegin(),
                                      namesIntersection.cend()).join()
                             << "!";
        return;
    }

    if (reset)
        beginResetModel();

    auto leftRoles = leftRoleNames.keys();
    auto maxLeftRole = std::max_element(leftRoles.cbegin(), leftRoles.cend());
    auto rightRolesOffset = *maxLeftRole + 1;
    auto roleNames = leftRoleNames;
    QVector<int> joinedRoles;

    auto i = rightRoleNames.constBegin();
    while (i != rightRoleNames.constEnd()) {
        if (i.value() != m_joinRole) {
            auto roleWithOffset = i.key() + rightRolesOffset;
            roleNames.insert(roleWithOffset, i.value());
            joinedRoles.append(roleWithOffset);
        }
        ++i;
    }

    m_roleNames = std::move(roleNames);
    m_joinedRoles = std::move(joinedRoles);
    m_leftModelJoinRole = leftRoleNames.key(m_joinRole.toUtf8());
    m_rightModelJoinRole = rightRoleNames.key(m_joinRole.toUtf8());
    m_rightModelRolesOffset = rightRolesOffset;

    m_leftRoleNames = std::move(leftRoleNames);
    m_rightRoleNames = std::move(rightRoleNames);

    clearRightIndex();

    disconnect(m_leftModel, nullptr, this, nullptr);
    disconnect(m_rightModel, nullptr, this, nullptr);

    connectRightModelSignals();
    connectLeftModelSignals();

    m_initialized = true;
    m_rolesFetched = false;

    if (reset)
        endResetModel();
}

/*
    Connects only signals indicating that source models may be ready for
    initialization. No other changes are tracked then.

    Some models may have roles undefined until first row is inserted, like
    ListModel, therefore in such cases initialization must be deferred until
    first insertion.
*/
void LeftJoinModel::connectInitializationSignals()
{
    const auto tryInitialize = [this] { initializeIfReady(m_rolesFetched); };

    for (const auto& model : { m_leftModel, m_rightModel }) {
        if (model == nullptr)
            continue;

        disconnect(model, nullptr, this, nullptr);

        connect(model, &QAbstractItemModel::modelReset, this, tryInitialize);
        connect(model, &QAbstractItemModel::rowsInserted, this, tryInitialize);
    }
}

void LeftJoinModel::connectLeftModelSignals()
{
    connect(m_leftModel, &QAbstractItemModel::dataChanged, this,
            [this](auto& topLeft, auto& bottomRight, auto& roles) {

        auto tl = index(topLeft.row());
        auto br = index(bottomRight.row());

        if (roles.contains(m_leftModelJoinRole))
            emit dataChanged(tl, br, m_joinedRoles + roles);
        else
            emit dataChanged(tl, br, roles);
    });

    connect(m_leftModel, &QAbstractItemModel::rowsAboutToBeInserted,
            this, [this](const QModelIndex& parent, int first, int last) {
        if (!parent.isValid())
            beginInsertRows({}, first, last);
    });

    connect(m_leftModel, &QAbstractItemModel::rowsInserted,
            this, [this](const QModelIndex& parent, int /*first*/, int /*last*/) {
        if (!parent.isValid())
            endInsertRows();
    });

    connect(m_leftModel, &QAbstractItemModel::rowsAboutToBeRemoved,
            this, [this](const QModelIndex& parent, int first, int last) {
        if (!parent.isValid())
            beginRemoveRows({}, first, last);
    });

    connect(m_leftModel, &QAbstractItemModel::rowsRemoved,
            this, [this](const QModelIndex& parent, int /*first*/, int /*last*/) {
        if (!parent.isValid())
            endRemoveRows();
    });

    connect(m_leftModel, &QAbstractItemModel::rowsAboutToBeMoved,
            this, [this](const QModelIndex &sourceParent, int sourceStart,
                int sourceEnd, const QModelIndex &destinationParent, int destinationRow) {
        if (!sourceParent.isValid() && !destinationParent.isValid())
            beginMoveRows({}, sourceStart, sourceEnd, {}, destinationRow);
    });

    connect(m_leftModel, &QAbstractItemModel::rowsMoved,
            this, [this](const QModelIndex &sourceParent, int /*sourceStart*/,
                int /*sourceEnd*/, const QModelIndex &destinationParent, int /*destinationRow*/) {
        if (!sourceParent.isValid() && !destinationParent.isValid())
            endMoveRows();
    });

    connect(m_leftModel, &QAbstractItemModel::layoutAboutToBeChanged, this, [this]() {
        emit layoutAboutToBeChanged();

        const auto persistentIndexes = persistentIndexList();

        for (const QModelIndex& persistentIndex: persistentIndexes) {
            m_proxyIndexes << persistentIndex;
            Q_ASSERT(persistentIndex.isValid());
            const auto srcIndex = m_leftModel->index(
                        persistentIndex.row(),
                        persistentIndex.column());

            Q_ASSERT(srcIndex.isValid());
            m_layoutChangePersistentIndexes << srcIndex;
        }
    });

    connect(m_leftModel, &QAbstractItemModel::layoutChanged, this, [this]() {
        for (int i = 0; i < m_proxyIndexes.size(); ++i) {
            auto p = m_layoutChangePersistentIndexes.at(i);
            changePersistentIndex(m_proxyIndexes.at(i), index(
                                      p.row(), p.column(), p.parent()));
        }

        m_layoutChangePersistentIndexes.clear();
        m_proxyIndexes.clear();

        emit layoutChanged();
    });

    connect(m_leftModel, &QAbstractItemModel::modelAboutToBeReset, this,
            &LeftJoinModel::beginResetModel);

    connect(m_leftModel, &QAbstractItemModel::modelReset, this, [this] () {
        m_initialized = false;
        m_roleNames = {};
        initializeIfReady(false);

        if (!m_initialized) {
            connectInitializationSignals();

            // the model is already in use, late initialization must be notified
            m_rolesFetched = true;
        }

        this->endResetModel();
    });
}

void LeftJoinModel::connectRightModelSignals()
{
    clearRightIndex();

    const auto beginChange = [this] { m_rightModelChanging = true; };
    const auto endChange = [this] { clearRightIndex(); };

    connect(m_rightModel, &QAbstractItemModel::dataChanged, this,
            [this](auto& topLeft, auto& bottomRight, auto& roles) {
        if (topLeft.parent().isValid())
            return;

        const auto keysChanged = roles.isEmpty()
                || roles.contains(m_rightModelJoinRole);

        // Previous keys are not known so any row may be affected
        if (keysChanged || !topLeft.isValid() || !bottomRight.isValid()) {
            clearRightIndex();
            emitAllRowsChanged(m_joinedRoles);
            return;
        }

        QVector<int> rolesTranslated;

        for (auto role : roles) {
            if (m_rightRoleNames.contains(role))
                rolesTranslated.append(role + m_rightModelRolesOffset);
        }

        if (rolesTranslated.isEmpty())
            return;

        emitJoinedRowsChanged(rightKeys(topLeft.row(), bottomRight.row()),
                              rolesTranslated);
    });

    connect(m_rightModel, &QAbstractItemModel::rowsAboutToBeInserted, this,
            beginChange);

    connect(m_rightModel, &QAbstractItemModel::rowsInserted, this,
            [this](const QModelIndex& parent, int first, int last) {
        m_rightModelChanging = false;

        if (parent.isValid())
            return;

        const auto keys = rightKeys(first, last);

        // Extend the index when rows are appended in order not to rebuild it
        // every time when the model is being filled row by row.
        auto extended = m_rightIndexValid && last == m_rightModel->rowCount() - 1;

        for (int i = 0; extended && i < keys.size(); i++) {
            const auto key = toIndexKey(keys[i]);

            extended = key.isValid() && key.userType() == m_rightIndexType;

            if (extended && !m_rightIndex.contains(key))
                m_rightIndex.insert(key, first + i);
        }

        if (extended)
            m_matchedRows.clear();
        else
            clearRightIndex();

        emitJoinedRowsChanged(keys, m_joinedRoles);
    });

    connect(m_rightModel, &QAbstractItemModel::rowsAboutToBeRemoved, this,
            [this](const QModelIndex& parent, int first, int last) {
        if (!parent.isValid())
            m_removedKeys = rightKeys(first, last);

        m_rightModelChanging = true;
    });

    connect(m_rightModel, &QAbstractItemModel::rowsRemoved, this, [this] {
        clearRightIndex();
        emitJoinedRowsChanged(std::exchange(m_removedKeys, {}), m_joinedRoles);
    });

    connect(m_rightModel, &QAbstractItemModel::rowsAboutToBeMoved, this, beginChange);
    connect(m_rightModel, &QAbstractItemModel::rowsMoved, this, endChange);
    connect(m_rightModel, &QAbstractItemModel::layoutAboutToBeChanged, this, beginChange);
    connect(m_rightModel, &QAbstractItemModel::layoutChanged, this, endChange);

    connect(m_rightModel, &QAbstractItemModel::modelAboutToBeReset, this, beginChange);
    connect(m_rightModel, &QAbstractItemModel::modelAboutToBeReset, this,
            &LeftJoinModel::beginResetModel);

    connect(m_rightModel, &QAbstractItemModel::modelReset, this, [this] () {
        m_initialized = false;
        m_roleNames = {};
        clearRightIndex();
        initializeIfReady(false);

        if (!m_initialized) {
            connectInitializationSignals();

            // the model is already in use, late initialization must be notified
            m_rolesFetched = true;
        }

        this->endResetModel();
    });
}

QVariant LeftJoinModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || m_leftModel == nullptr)
        return {};

    auto idx = m_leftModel->index(index.row(), index.column());

    if (role < m_rightModelRolesOffset)
        return m_leftModel->data(idx, role);

    if (m_rightModel == nullptr)
        return {};

    auto joinRoleLeftValue = m_leftModel->data(idx, m_leftModelJoinRole);

    const auto row = findRightRow(joinRoleLeftValue);

    if (row == -1)
        return {};

    return m_rightModel->data(m_rightModel->index(row, 0),
                              role - m_rightModelRolesOffset);
}

void LeftJoinModel::buildRightIndex() const
{
    const auto count = m_rightModel->rowCount();

    m_rightIndex.reserve(count);
    m_rightIndexValid = true;

    for (int row = 0; row < count; row++) {
        const auto key = toIndexKey(m_rightModel->data(
                    m_rightModel->index(row, 0), m_rightModelJoinRole));

        if (row == 0)
            m_rightIndexType = key.userType();

        if (!key.isValid() || key.userType() != m_rightIndexType) {
            m_rightIndexType = QMetaType::UnknownType;
            m_rightIndex.clear();
            return;
        }

        // the first matching row is used
        if (!m_rightIndex.contains(key))
            m_rightIndex.insert(key, row);
    }
}

void LeftJoinModel::clearRightIndex()
{
    m_rightIndex.clear();
    m_matchedRows.clear();
    m_rightIndexType = QMetaType::UnknownType;
    m_rightIndexValid = false;
    m_rightModelChanging = false;
}

int LeftJoinModel::findRightRow(const QVariant& key) const
{
    if (m_rightModelChanging)
        return matchRightRow(key);

    if (!m_rightIndexValid)
        buildRightIndex();

    if (m_rightIndexType != QMetaType::UnknownType) {
        const auto indexKey = toIndexKey(key);

        if (indexKey.userType() == m_rightIndexType)
            return m_rightIndex.value(indexKey, -1);
    }

    // Values of different types may be equal (e.g. 1 and "1"), what can't be
    // determined using hashes.
    auto it = m_matchedRows.constFind(key);

    if (it == m_matchedRows.constEnd())
        it = m_matchedRows.insert(key, matchRightRow(key));

    return *it;
}

int LeftJoinModel::matchRightRow(const QVariant& key) const
{
    const auto match = m_rightModel->match(
                m_rightModel->index(0, 0), m_rightModelJoinRole, key, 1,
                Qt::MatchExactly);

    return match.isEmpty() ? -1 : match.constFirst().row();
}

QVariantList LeftJoinModel::rightKeys(int first, int last) const
{
    QVariantList keys;
    keys.reserve(last - first + 1);

    for (int row = first; row <= last; row++)
        keys.append(m_rightModel->data(m_rightModel->index(row, 0),
                                       m_rightModelJoinRole));
    return keys;
}

void LeftJoinModel::emitAllRowsChanged(const QVector<int>& roles)
{
    const auto count = rowCount();

    // empty list of roles would mean that all of them changed
    if (count == 0 || roles.isEmpty())
        return;

    emit dataChanged(index(0), index(count - 1), roles);
}

/*
    Emits single dataChanged with the range from the first to the last row having
    one of given keys. If keys can't be reliably compared using hashes, rows are
    assumed to be affected.
*/
void LeftJoinModel::emitJoinedRowsChanged(const QVariantList& keys,
                                          const QVector<int>& roles)
{
    if (keys.isEmpty())
        return;

    const auto keysType = toIndexKey(keys.constFirst()).userType();
    QSet<QVariant> indexKeys;

    for (const auto& key : keys) {
        auto indexKey = toIndexKey(key);

        if (!indexKey.isValid() || indexKey.userType() != keysType) {
            emitAllRowsChanged(roles);
            return;
        }

        indexKeys.insert(std::move(indexKey));
    }

    const auto isAffected = [&](int row) {
        const auto key = toIndexKey(m_leftModel->data(
                    m_leftModel->index(row, 0), m_leftModelJoinRole));

        return key.userType() != keysType || indexKeys.contains(key);
    };

    const auto count = rowCount();
    int first = 0;

    while (first < count && !isAffected(first))
        first++;

    if (first == count || roles.isEmpty())
        return;

    int last = count - 1;

    while (last > first && !isAffected(last))
        last--;

    emit dataChanged(index(first), index(last), roles);
}

void LeftJoinModel::setLeftModel(QAbstractItemModel* model)
{
    if (m_leftModel == model)
        return;

    if (m_leftModel)
        disconnect(m_leftModel, nullptr, this, nullptr);

    bool was_initialized = m_initialized;

    if (was_initialized) {
        beginResetModel();
        m_rolesFetched = false;
        clearRightIndex();
    }

    m_initialized = false;
    m_leftModel = model;
    m_roleNames = {};

    connectInitializationSignals();

    emit leftModelChanged();

    initializeIfReady(!was_initialized && m_rolesFetched);

    if (was_initialized) {
        // the model is already in use, late initialization must be notified
        if (!m_initialized)
            m_rolesFetched = true;

        endResetModel();
    }
}

/*!
    \qmlproperty any LeftJoinModel::leftModel

    This property holds the left model used for the join. It's also base model
    because the proxy contains all data from the left model and the same row
    count.
*/
QAbstractItemModel* LeftJoinModel::leftModel() const
{
    return m_leftModel;
}

void LeftJoinModel::setRightModel(QAbstractItemModel* model)
{
    if (m_rightModel == model)
        return;

    if (m_rightModel)
        disconnect(m_rightModel, nullptr, this, nullptr);

    if (m_initialized &&
            (model == nullptr || model->roleNames() == m_rightRoleNames)) {

        m_rightModel = model;

        if (m_rightModel)
            connectRightModelSignals();

        emit rightModelChanged();
        clearRightIndex();

        auto count = rowCount();

        if (count > 0)
            emit dataChanged(index(0), index(count - 1), m_joinedRoles);

        return;
    }

    bool was_initialized = m_initialized;

    if (was_initialized) {
        beginResetModel();
        m_rolesFetched = false;
        clearRightIndex();
    }

    m_initialized = false;
    m_rightModel = model;
    m_roleNames = {};

    connectInitializationSignals();

    emit rightModelChanged();

    initializeIfReady(!was_initialized && m_rolesFetched);

    if (was_initialized) {
        // the model is already in use, late initialization must be notified
        if (!m_initialized)
            m_rolesFetched = true;

        endResetModel();
    }
}

/*!
    \qmlproperty any LeftJoinModel::rightModel

    This property holds the right model used for the join. Only the rows that
    match the left model are used.
*/
QAbstractItemModel* LeftJoinModel::rightModel() const
{
    return m_rightModel;
}

void LeftJoinModel::setJoinRole(const QString& joinRole)
{
    if (m_joinRole.isEmpty() && joinRole.isEmpty())
        return;

    if (!m_joinRole.isEmpty()) {
        qWarning("Changing join role is not supported!");
        return;
    }

    m_joinRole = joinRole;

    emit joinRoleChanged();

    initializeIfReady(m_rolesFetched);
}

/*!
    \qmlproperty any LeftJoinModel::joinRole

    This property holds the name of the role used for matching between left and
    right model. Both left and right models must contain role of that name.
*/
const QString& LeftJoinModel::joinRole() const
{
    return m_joinRole;
}

void LeftJoinModel::setRolesToJoin(const QStringList& roles)
{
    if (m_rolesToJoin == roles)
        return;

    m_rolesToJoin = roles;
    emit rolesToJoinChanged();
}

/*!
    \qmlproperty any LeftJoinModel::rolesToJoin

    This property holds the names of the roles intended to be joined from the
    right model. Those names must be different than role names of the left model.
*/
const QStringList &LeftJoinModel::rolesToJoin() const
{
    return m_rolesToJoin;
}

/*!
    \qmlproperty int LeftJoinModel::cacheSize

    This property has no effect. It's kept for compatibility, all rows of the
    right model are indexed.
*/
qsizetype LeftJoinModel::cacheSize() const
{
    return m_cacheSize;
}

void LeftJoinModel::setCacheSize(qsizetype size)
{
    if (m_cacheSize == size)
        return;

    m_cacheSize = size;
    emit cacheSizeChanged();
}

int LeftJoinModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;

    return m_leftModel == nullptr || !m_initialized
            ? 0 : m_leftModel->rowCount();
}

QHash<int, QByteArray> LeftJoinModel::roleNames() const
{
    m_rolesFetched = true;
    return m_roleNames;
}

} // namespace qtmt
