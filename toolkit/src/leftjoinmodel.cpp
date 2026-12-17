#include "qtmodelstoolkit/leftjoinmodel.h"

#include <QDebug>
#include <QVariant>

#include <algorithm>

#include <QHash>
#include <QMetaType>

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

// for QCache to work with QVariant as a key.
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
    m_rightModelCache.setMaxCost(m_cacheSize);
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
    connect(m_rightModel, &QAbstractItemModel::dataChanged, this,
            [this](auto& /*topLeft*/, auto& /*bottomRight*/, auto& roles) {
        QVector<int> rolesTranslated;

        if (roles.contains(m_rightModelJoinRole)) {
            rolesTranslated = m_joinedRoles;
        } else {
            rolesTranslated = roles;

            for (auto& role : rolesTranslated)
                role += m_rightModelRolesOffset;
        }

        clearCache();
        emit dataChanged(index(0), index(rowCount() - 1), rolesTranslated);
    });

    auto emitJoinedRolesChanged = [this] {
        clearCache();
        emit dataChanged(index(0), index(rowCount() - 1), m_joinedRoles);
    };

    connect(m_rightModel, &QAbstractItemModel::rowsRemoved, this,
            emitJoinedRolesChanged);
    connect(m_rightModel, &QAbstractItemModel::rowsInserted, this,
            emitJoinedRolesChanged);
    connect(m_rightModel, &QAbstractItemModel::modelAboutToBeReset, this,
            &LeftJoinModel::beginResetModel);

    connect(m_rightModel, &QAbstractItemModel::modelReset, this, [this] () {
        m_initialized = false;
        m_roleNames = {};
        clearCache();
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

    if (auto cachedIndex = m_rightModelCache.object(joinRoleLeftValue)) {
        if (cachedIndex->isValid()) {
            return m_rightModel->data(*cachedIndex, role - m_rightModelRolesOffset);
        }
    }

    QModelIndexList match = m_rightModel->match(
                m_rightModel->index(0, 0), m_rightModelJoinRole,
                joinRoleLeftValue, 1, Qt::MatchExactly);

    if (match.isEmpty())
        return {};

    QPersistentModelIndex persistentMatch = match.constFirst();
    m_rightModelCache.insert(joinRoleLeftValue, new QPersistentModelIndex(persistentMatch));

    return persistentMatch.data(role - m_rightModelRolesOffset);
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
        clearCache();
    }

    m_initialized = false;
    m_leftModel = model;
    m_roleNames = {};

    connect(m_leftModel, &QAbstractItemModel::modelReset,
            this, [this]() { initializeIfReady(m_rolesFetched); });

    // Some models may have roles undefined until first row is inserted,
    // like ListModel, therefore in such cases initialization must be deferred
    // until first insertion.
    connect(m_leftModel, &QAbstractItemModel::rowsInserted,
            this, [this]() { initializeIfReady(m_rolesFetched); });

    emit leftModelChanged();

    initializeIfReady(!was_initialized && m_rolesFetched);

    if (was_initialized)
        endResetModel();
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
        clearCache();

        auto count = rowCount();

        if (count > 0)
            emit dataChanged(index(0), index(count - 1), m_joinedRoles);

        return;
    }

    bool was_initialized = m_initialized;

    if (was_initialized) {
        beginResetModel();
        m_rolesFetched = false;
        clearCache();
    }

    m_initialized = false;
    m_rightModel = model;
    m_roleNames = {};

    connect(m_rightModel, &QAbstractItemModel::modelReset,
            this, [this]() { initializeIfReady(m_rolesFetched); });

    // see: LeftJoinModel::setLeftModel
    connect(m_rightModel, &QAbstractItemModel::rowsInserted,
            this, [this]() { initializeIfReady(m_rolesFetched); });

    emit rightModelChanged();

    initializeIfReady(!was_initialized && m_rolesFetched);

    if (was_initialized)
        endResetModel();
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

qsizetype LeftJoinModel::cacheSize() const
{
    return m_cacheSize;
}

void LeftJoinModel::setCacheSize(qsizetype size)
{
    if (m_cacheSize == size)
        return;

    m_cacheSize = size;
    m_rightModelCache.setMaxCost(m_cacheSize);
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

void LeftJoinModel::clearCache()
{
    m_rightModelCache.clear();
}

} // namespace qtmt
