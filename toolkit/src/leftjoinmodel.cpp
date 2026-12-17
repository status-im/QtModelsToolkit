#include "qtmodelstoolkit/leftjoinmodel.h"

#include <QDebug>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include <QDateTime>
#include <QHash>
#include <QMetaType>
#include <QSet>

namespace qtmt {

/*
    Models may hold the same number in different types, e.g. numbers in ListModel
    are doubles. Whole numbers are stored as int, or as qlonglong if they don't
    fit, so they can be compared and hashed regardless of the original type.
*/
LeftJoinModel::JoinKey::JoinKey(QVariant key)
    : value{std::move(key)}
{
    qlonglong number = 0;

    switch (value.typeId()) {
        case QMetaType::Int:
        case QMetaType::QString:
            return;
        case QMetaType::Float:
        case QMetaType::Double: {
            const auto real = value.toDouble();

            // not a whole number in range of qlonglong: [-2^63, 2^63)
            if (!(real >= -0x1p63 && real < 0x1p63) || real != std::trunc(real)) {
                value = real;
                return;
            }

            number = static_cast<qlonglong>(real);
            break;
        }
        case QMetaType::UInt:
        case QMetaType::Long:
        case QMetaType::LongLong:
        case QMetaType::Short:
        case QMetaType::UShort:
            number = value.toLongLong();
            break;
        case QMetaType::ULong:
        case QMetaType::ULongLong: {
            const auto unsignedNumber = value.toULongLong();

            // out of range of qlonglong
            if (unsignedNumber > std::numeric_limits<qlonglong>::max()) {
                value = unsignedNumber;
                return;
            }

            number = static_cast<qlonglong>(unsignedNumber);
            break;
        }
        default:
            if (!(value.metaType().flags() & QMetaType::IsEnumeration))
                return;

            number = value.toLongLong();
    }

    if (number == static_cast<int>(number))
        value = static_cast<int>(number);
    else
        value = number;
}

/*
    Equality of QVariants is not enough because values of different types may be
    equal and it's not transitive then, e.g. "1" and "01" are equal to 1.0 but
    not to each other.
*/
bool LeftJoinModel::JoinKey::operator==(const JoinKey& other) const
{
    return value.metaType() == other.value.metaType() && value == other.value;
}

size_t LeftJoinModel::JoinKey::hash(size_t seed) const
{
    switch (value.typeId()) {
        case QMetaType::Int:
            return ::qHash(value.toInt(), seed);
        case QMetaType::LongLong:
            return ::qHash(value.toLongLong(), seed);
        case QMetaType::ULongLong:
            return ::qHash(value.toULongLong(), seed);
        case QMetaType::Double:
            return ::qHash(value.toDouble(), seed);
        case QMetaType::QDateTime:
            // equal when it's the same moment, regardless of the time zone
            return ::qHash(value.toDateTime(), seed);
        default:
            // Strings and types convertible to them. Others get the same hash,
            // they are still distinguished by comparison.
            return ::qHash(value.toString(), seed);
    }
}

/*!
    \qmltype LeftJoinModel
    \inherits QAbstractListModel
    \inqmlmodule QtModelsToolkit
    \ingroup ProxyModels
    \brief Proxy model joining two models in a SQL LEFT JOIN fasion.

    It allows joining two models similarly as two tables can be joined in SQL
    using LEFT JOIN operation. Established join is fully dynamic - all changes
    in source models are reflected in the output model.

    Rows are joined when values of the join role are equal in both models.
    Numbers are compared regardless of their type, e.g. \c 1 from ListModel
    matches an int from a C++ model. Other values must be of the same type, e.g.
    a number and a string never match. When more rows of the right model match,
    the first one is used.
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
        if (m_rightIndexValid && last == m_rightModel->rowCount() - 1)
            addToRightIndex(first, last);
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
    connect(m_rightModel, &QAbstractItemModel::rowsMoved, this,
            &LeftJoinModel::onRightModelReordered);
    connect(m_rightModel, &QAbstractItemModel::layoutAboutToBeChanged, this, beginChange);
    connect(m_rightModel, &QAbstractItemModel::layoutChanged, this,
            &LeftJoinModel::onRightModelReordered);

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

void LeftJoinModel::addToRightIndex(int first, int last) const
{
    m_rightIndex.reserve(last + 1);

    for (int row = first; row <= last; row++) {
        const JoinKey key{ rightKey(row) };

        // the first matching row is used
        if (!m_rightIndex.contains(key))
            m_rightIndex.insert(key, row);
    }
}

/*
    The first matching row is used, so joined values depend on the order of rows
    if keys are not unique. They may also change if rows were added or removed
    within a layout change. If it's not known, they are assumed to be changed.
*/
void LeftJoinModel::onRightModelReordered()
{
    const auto uniqueKeys = m_rightIndexValid
            ? static_cast<int>(m_rightIndex.size()) : m_rightUniqueKeys;

    clearRightIndex();

    if (uniqueKeys == m_rightModel->rowCount())
        m_rightUniqueKeys = uniqueKeys;
    else
        emitAllRowsChanged(m_joinedRoles);
}

void LeftJoinModel::clearRightIndex()
{
    m_rightIndex.clear();
    m_rightIndexValid = false;
    m_rightUniqueKeys = -1;
    m_rightModelChanging = false;
}

int LeftJoinModel::findRightRow(const QVariant& value) const
{
    const JoinKey key{ value };

    // rows can't be remembered
    if (m_rightModelChanging) {
        const auto count = m_rightModel->rowCount();

        for (int row = 0; row < count; row++) {
            if (key == JoinKey{ rightKey(row) })
                return row;
        }

        return -1;
    }

    if (!m_rightIndexValid) {
        addToRightIndex(0, m_rightModel->rowCount() - 1);
        m_rightIndexValid = true;
    }

    return m_rightIndex.value(key, -1);
}

QVariant LeftJoinModel::rightKey(int row) const
{
    return m_rightModel->data(m_rightModel->index(row, 0), m_rightModelJoinRole);
}

QVariantList LeftJoinModel::rightKeys(int first, int last) const
{
    QVariantList keys;
    keys.reserve(last - first + 1);

    for (int row = first; row <= last; row++)
        keys.append(rightKey(row));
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
    one of given keys.
*/
void LeftJoinModel::emitJoinedRowsChanged(const QVariantList& keys,
                                          const QVector<int>& roles)
{
    if (keys.isEmpty())
        return;

    QSet<JoinKey> joinKeys;

    for (const auto& key : keys)
        joinKeys.insert(JoinKey{ key });

    const auto isAffected = [&](int row) {
        return joinKeys.contains(JoinKey{ m_leftModel->data(
                    m_leftModel->index(row, 0), m_leftModelJoinRole) });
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
