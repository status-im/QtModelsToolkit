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

    \note The models must not be based on the same source model, also when it's
    used via proxies, e.g. as two differently filtered models. Changes of both
    models overlap then, which leads to wrong notifications and joined values. A
    warning is printed when such changes are detected, but it's not always
    possible.
*/
LeftJoinModel::LeftJoinModel(QObject* parent)
    : QAbstractListModel{parent}
{
}

void LeftJoinModel::initializeIfReady(bool reset)
{
    // Rows of the left model can't be exposed in the middle of a change,
    // initialization is done when it's finished.
    if (m_leftModelChanging)
        return;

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

        if (!rolesToJoin.contains(m_joinRole))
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
        connect(model, &QAbstractItemModel::rowsRemoved, this, tryInitialize);
        connect(model, &QAbstractItemModel::rowsMoved, this, tryInitialize);
        connect(model, &QAbstractItemModel::layoutChanged, this, tryInitialize);
    }

    if (m_leftModel)
        connect(m_leftModel, &QObject::destroyed, this,
                &LeftJoinModel::onLeftModelDestroyed, Qt::QueuedConnection);

    if (m_rightModel)
        connect(m_rightModel, &QObject::destroyed, this,
                &LeftJoinModel::onRightModelDestroyed, Qt::QueuedConnection);
}

/*
    Keeps the flags telling if the source models are in the middle of a change of
    rows. Connected before all other handlers and for the whole time the model is
    in use, therefore a separate receiver is used.
*/
void LeftJoinModel::trackChanges(QAbstractItemModel* previousModel,
                                 QAbstractItemModel* model, bool& changing)
{
    changing = false;

    if (previousModel)
        disconnect(previousModel, nullptr, &m_changesTracker, nullptr);

    if (model == nullptr)
        return;

    const auto begin = [this, &changing] {
        changing = true;

        if (m_leftModelChanging && m_rightModelChanging && !m_overlapReported) {
            m_overlapReported = true;
            qWarning("LeftJoinModel: left and right models are changing at the "
                     "same time. Models based on the same source model are not "
                     "supported.");
        }
    };
    const auto end = [&changing] { changing = false; };

    using Model = QAbstractItemModel;
    const auto receiver = &m_changesTracker;

    connect(model, &Model::rowsAboutToBeInserted, receiver, begin);
    connect(model, &Model::rowsAboutToBeRemoved, receiver, begin);
    connect(model, &Model::rowsAboutToBeMoved, receiver, begin);
    connect(model, &Model::layoutAboutToBeChanged, receiver, begin);
    connect(model, &Model::modelAboutToBeReset, receiver, begin);

    connect(model, &Model::rowsInserted, receiver, end);
    connect(model, &Model::rowsRemoved, receiver, end);
    connect(model, &Model::rowsMoved, receiver, end);
    connect(model, &Model::layoutChanged, receiver, end);
    connect(model, &Model::modelReset, receiver, end);
}

void LeftJoinModel::connectLeftModelSignals()
{
    connect(m_leftModel, &QAbstractItemModel::dataChanged, this,
            [this](auto& topLeft, auto& bottomRight, auto& roles) {
        if (topLeft.parent().isValid())
            return;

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

    connect(m_leftModel, &QAbstractItemModel::layoutAboutToBeChanged, this,
            [this](const QList<QPersistentModelIndex>& /*parents*/,
                   QAbstractItemModel::LayoutChangeHint hint) {
        emit layoutAboutToBeChanged({}, hint);

        const auto persistentIndexes = persistentIndexList();
        m_layoutChangeIndexes.reserve(persistentIndexes.size());

        for (const QModelIndex& proxyIndex : persistentIndexes) {
            Q_ASSERT(proxyIndex.isValid());
            const auto sourceIndex = m_leftModel->index(proxyIndex.row(), 0);

            Q_ASSERT(sourceIndex.isValid());
            m_layoutChangeIndexes.append({ proxyIndex, sourceIndex });
        }
    });

    connect(m_leftModel, &QAbstractItemModel::layoutChanged, this,
            [this](const QList<QPersistentModelIndex>& /*parents*/,
                   QAbstractItemModel::LayoutChangeHint hint) {
        for (const auto& [proxyIndex, sourceIndex] : std::as_const(m_layoutChangeIndexes))
            changePersistentIndex(proxyIndex, index(sourceIndex.row()));

        m_layoutChangeIndexes.clear();

        emit layoutChanged({}, hint);
    });

    connect(m_leftModel, &QAbstractItemModel::modelAboutToBeReset, this,
            &LeftJoinModel::beginResetModel);

    connect(m_leftModel, &QAbstractItemModel::modelReset, this,
            &LeftJoinModel::onSourceModelReset);

    connect(m_leftModel, &QObject::destroyed, this,
            &LeftJoinModel::onLeftModelDestroyed, Qt::QueuedConnection);
}

void LeftJoinModel::connectRightModelSignals()
{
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

    connect(m_rightModel, &QAbstractItemModel::rowsInserted, this,
            [this](const QModelIndex& parent, int first, int last) {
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
    });

    connect(m_rightModel, &QAbstractItemModel::rowsRemoved, this, [this] {
        clearRightIndex();
        emitJoinedRowsChanged(std::exchange(m_removedKeys, {}), m_joinedRoles);
    });

    connect(m_rightModel, &QAbstractItemModel::rowsMoved, this,
            &LeftJoinModel::onRightModelReordered);
    connect(m_rightModel, &QAbstractItemModel::layoutChanged, this,
            &LeftJoinModel::onRightModelLayoutChanged);

    connect(m_rightModel, &QAbstractItemModel::modelAboutToBeReset, this,
            &LeftJoinModel::beginResetModel);

    connect(m_rightModel, &QAbstractItemModel::modelReset, this,
            &LeftJoinModel::onSourceModelReset);

    connect(m_rightModel, &QObject::destroyed, this,
            &LeftJoinModel::onRightModelDestroyed, Qt::QueuedConnection);
}

void LeftJoinModel::onSourceModelReset()
{
    // The right model was removed after initialization, rows of the left one are
    // still exposed.
    if (m_initialized && m_rightModel == nullptr && hasLeftModelRoles()) {
        endResetModel();
        return;
    }

    m_initialized = false;
    m_roleNames = {};
    clearRightIndex();
    initializeIfReady(false);

    if (!m_initialized) {
        connectInitializationSignals();

        // the model is already in use, late initialization must be notified
        m_rolesFetched = true;
    }

    endResetModel();
}

// Checks if roles of the left model are the same as during the initialization
bool LeftJoinModel::hasLeftModelRoles() const
{
    auto roleNames = m_roleNames;

    for (const auto role : m_joinedRoles)
        roleNames.remove(role);

    return roleNames == m_leftModel->roleNames();
}

/*
    Called via queued connections. Other users of the destroyed model may not
    know yet that it's destroyed, notifying immediately may lead to accessing it
    via them.
*/
void LeftJoinModel::onLeftModelDestroyed()
{
    // replaced in the meantime
    if (m_leftModel)
        return;

    replaceSourceModel(m_leftModel, nullptr, &LeftJoinModel::leftModelChanged);
}

void LeftJoinModel::onRightModelDestroyed()
{
    // replaced in the meantime
    if (m_rightModel)
        return;

    clearRightIndex();

    emit rightModelChanged();
    emitAllRowsChanged(m_joinedRoles);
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
    if keys are not unique. If it's not known, they are assumed to be changed.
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

/*
    Some models, e.g. SortFilterProxyModel, add, remove or replace rows within a
    layout change. Joined values are the same only if keys are unique and none of
    them is new.
*/
void LeftJoinModel::onRightModelLayoutChanged()
{
    const auto wasIndexed = m_rightIndexValid;
    const auto previousIndex = m_rightIndex;

    clearRightIndex();

    if (wasIndexed) {
        const auto count = m_rightModel->rowCount();

        addToRightIndex(0, count - 1);
        m_rightIndexValid = true;

        if (previousIndex.size() == count && m_rightIndex.size() == count
                && std::all_of(m_rightIndex.keyBegin(), m_rightIndex.keyEnd(),
                               [&previousIndex](const JoinKey& key) {
                                   return previousIndex.contains(key);
                               }))
            return;
    }

    emitAllRowsChanged(m_joinedRoles);
}

void LeftJoinModel::clearRightIndex()
{
    m_rightIndex.clear();
    m_rightIndexValid = false;
    m_rightUniqueKeys = -1;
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

    trackChanges(m_leftModel, model, m_leftModelChanging);
    replaceSourceModel(m_leftModel, model, &LeftJoinModel::leftModelChanged);
}

/*
    Replaces left or right model with the one given, resetting the proxy if it
    was initialized. Initializes it again if possible.
*/
void LeftJoinModel::replaceSourceModel(QPointer<QAbstractItemModel>& target,
                                       QAbstractItemModel* model,
                                       void (LeftJoinModel::*changedSignal)())
{
    const bool wasInitialized = m_initialized;

    if (wasInitialized) {
        beginResetModel();
        m_rolesFetched = false;
        clearRightIndex();
    }

    m_initialized = false;
    target = model;
    m_roleNames = {};

    connectInitializationSignals();

    emit (this->*changedSignal)();

    initializeIfReady(!wasInitialized && m_rolesFetched);

    if (wasInitialized) {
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
    count. When the model is destroyed, the property is set to null and the
    proxy is reset asynchronously, after returning to the event loop.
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

    trackChanges(m_rightModel, model, m_rightModelChanging);

    if (m_initialized &&
            (model == nullptr || model->roleNames() == m_rightRoleNames)) {

        m_rightModel = model;
        clearRightIndex();

        if (m_rightModel)
            connectRightModelSignals();

        emit rightModelChanged();
        emitAllRowsChanged(m_joinedRoles);
        return;
    }

    replaceSourceModel(m_rightModel, model, &LeftJoinModel::rightModelChanged);
}

/*!
    \qmlproperty any LeftJoinModel::rightModel

    This property holds the right model used for the join. Only the rows that
    match the left model are used. When the model is destroyed, the property is
    set to null and values of the joined roles become undefined. It's notified
    asynchronously, after returning to the event loop.
*/
QAbstractItemModel* LeftJoinModel::rightModel() const
{
    return m_rightModel;
}

void LeftJoinModel::setJoinRole(const QString& joinRole)
{
    if (m_joinRole == joinRole)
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

    if (m_initialized) {
        qWarning("Changing roles to join after initialization is not supported!");
        return;
    }

    m_rolesToJoin = roles;
    emit rolesToJoinChanged();
}

/*!
    \qmlproperty any LeftJoinModel::rolesToJoin

    This property holds the names of the roles intended to be joined from the
    right model. Those names must be different than role names of the left model.
    It can't be changed once the model is initialized.
*/
const QStringList &LeftJoinModel::rolesToJoin() const
{
    return m_rolesToJoin;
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
