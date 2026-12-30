#include "qtmodelstoolkit/groupingmodel.h"

#include <iterator>

#include <QDebug>
#include <QPointer>

/*!
    \qmltype GroupingModel
    \inherits QAbstractProxyModel
    \inqmlmodule QtModelsToolkit
    \ingroup ProxyModels
    \brief Proxy model grouping rows into submodels by value of given role.

    The proxy groups consecutive rows with the same value of role
    \l groupingRoleName into submodel and exposed under role name
    \l submodelRoleName. Only the first row from the group remains in the
    top-level model (with additional role holding the grouped submodel).

    The proxy is reset when rows of the source model are moved, or when values of
    the grouping role are changed in a way that rows have to be grouped
    differently.

    When the source model is destroyed, the proxy is reset asynchronously,
    after returning to the event loop. Until then the rows are exposed as
    empty ones.
*/

namespace {

QVariant data(QAbstractItemModel* model, int row, int role) {
    return model->data(model->index(row, 0), role);
}

} // unnamed namespace

namespace qtmt {

class RangeModel : public QAbstractListModel
{
    Q_OBJECT

public:
    explicit RangeModel(QAbstractItemModel* sourceModel,
                        const std::vector<GroupingModel::Entry>& entries, int from, int to)
        : m_sourceModel(sourceModel), m_entries(entries), m_from(from), m_to(to)
    {
    }

    using QAbstractListModel::beginInsertRows;
    using QAbstractListModel::endInsertRows;
    using QAbstractListModel::beginRemoveRows;
    using QAbstractListModel::endRemoveRows;

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || m_sourceModel == nullptr)
            return {};

        auto sourceIndex = m_entries[index.row() + m_from].sourceIndex;

        return m_sourceModel->data(m_sourceModel->index(sourceIndex,
                                                        index.column()), role);
    }

    QHash<int, QByteArray> roleNames() const override
    {
        if (m_sourceModel == nullptr)
            return {};

        return m_sourceModel->roleNames();
    }

    int rowCount(const QModelIndex& parent = {}) const override
    {
        if (parent.isValid())
            return 0;

        Q_ASSERT(m_to - m_from >= 0);
        return m_to - m_from + 1;
    }

    int& from()
    {
        return m_from;
    }

    int& to() {
        return m_to;
    }

    void shift(int offset)
    {
        m_from += offset;
        m_to += offset;
    }

private:
    QPointer<QAbstractItemModel> m_sourceModel;
    const std::vector<GroupingModel::Entry>& m_entries;
    int m_from = 0;
    int m_to = 0;
};

GroupingModel::GroupingModel(QObject* parent)
    : QAbstractProxyModel{parent}
{
}

GroupingModel::~GroupingModel() = default;

void GroupingModel::setSourceModel(QAbstractItemModel* model)
{
    if (sourceModel() == model)
        return;

    if (sourceModel() != nullptr)
        sourceModel()->disconnect(this);

    beginResetModel();

    QAbstractProxyModel::setSourceModel(model);

    if (model != nullptr)
        connectSignals(model);

    endResetModel();
}

QModelIndex GroupingModel::mapToSource(const QModelIndex& proxyIndex) const
{
    if (!sourceModel())
        return {};

    if (!proxyIndex.isValid() || proxyIndex.model() != this)
        return {};

    // the first row of the group
    auto destRow = m_submodels.at(proxyIndex.row())->from();
    auto sourceRow = m_entries.at(destRow).sourceIndex;

    return sourceModel()->index(sourceRow, proxyIndex.column());
}

QModelIndex GroupingModel::mapFromSource(const QModelIndex& sourceIndex) const
{
    if (!sourceIndex.isValid())
        return {};

    auto& entry = m_entries[sourceIndex.row()];
    auto submodel = entry.submodel;
    auto s = m_submodels[submodel].get();

    return s->index(entry.submodelIndex, 0);
}

void GroupingModel::setGroupingRoleName(const QString& groupingRoleName)
{
    if (m_groupingRoleName == groupingRoleName)
        return;

    // nothing to regroup when roles of the source are not known yet
    const bool resetNeeded = m_rolesInitialized;

    if (resetNeeded)
        beginResetModel();

    m_groupingRoleName = groupingRoleName;

    if (resetNeeded)
        endResetModel();

    emit groupingRoleNameChanged();
}

/*!
    \qmlproperty string GroupingModel::groupingRoleName

    This property holds the role name that the proxy is using to group rows of
    the source model. When the source model doesn't provide that role, the proxy
    has no rows.
*/
const QString &GroupingModel::groupingRoleName() const
{
    return m_groupingRoleName;
}

void GroupingModel::setSubmodelRoleName(const QString& submodelRoleName)
{
    if (m_submodelRoleName == submodelRoleName)
        return;

    if (!m_roleNames.isEmpty())
        beginResetModel();

    m_submodelRoleName = submodelRoleName;

    if (!m_roleNames.isEmpty())
        endResetModel();

    emit submodelRoleNameChanged();
}

/*!
    \qmlproperty string GroupingModel::submodelRoleName

    This property holds the role name that is used to expose the submodel
    with groupped rows.
*/
const QString& GroupingModel::submodelRoleName() const
{
    return m_submodelRoleName;
}

QVariant GroupingModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid()
        || static_cast<std::size_t>(index.row()) >= m_submodels.size())
        return {};

    if (role == m_submodelRole)
        return QVariant::fromValue(m_submodels[index.row()].get());

    // source model destroyed, reset pending
    if (sourceModel() == nullptr)
        return {};

    return sourceModel()->data(mapToSource(index), role);
}

QHash<int, QByteArray> GroupingModel::roleNames() const
{
    return m_roleNames;
}

int GroupingModel::columnCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;

    return 1;
}

int GroupingModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
        return 0;

    return m_submodels.size();
}

// The base class asks the source model, which may be a tree
bool GroupingModel::hasChildren(const QModelIndex& parent) const
{
    return rowCount(parent) > 0;
}

QModelIndex GroupingModel::index(int row, int column, const QModelIndex& parent) const
{
    if (parent.isValid())
        return {};

    if (row < 0 || column < 0 || row >= rowCount(parent)
            || column >= columnCount(parent))
        return {};

    return createIndex(row, column);
}

QModelIndex GroupingModel::parent(const QModelIndex& /*child*/) const
{
    return {};
}

void GroupingModel::resetInternalData()
{
    QAbstractProxyModel::resetInternalData();

    auto source = sourceModel();

    m_rolesInitialized = false;
    m_roleNames.clear();

    m_entries.clear();
    m_submodels.clear();

    if (source == nullptr)
        return;

    if (source->rowCount() > 0) {
        initRoles();
        initSubmodelRole();

        if (m_groupingRole)
            init();
    }
}

void GroupingModel::init()
{
    auto count = sourceModel()->rowCount();

    Q_ASSERT(m_groupingRole.has_value());

    QVariant previousVal;

    // from/to pair for every group
    std::vector<std::pair<int, int>> pairs;

    m_entries.reserve(count);
    int submodel = -1;

    for (int i = 0; i < count; i++) {
        auto val = sourceModel()->data(sourceModel()->index(i, 0), *m_groupingRole);

        if (val != previousVal || pairs.empty()) {
            submodel++;
            pairs.emplace_back(i, i);
        } else {
            pairs.back().second++;
        }

        m_entries.push_back({submodel, pairs.back().second - pairs.back().first, i});

        previousVal = val;
    }

    m_submodels.reserve(pairs.size());
    std::transform(pairs.cbegin(), pairs.cend(), std::back_inserter(m_submodels),
                   [this] (auto& entry) {
        return std::make_unique<RangeModel>(sourceModel(), m_entries, entry.first, entry.second);
    });
}

void GroupingModel::initRoles()
{
    auto roleNames = sourceModel()->roleNames();
    auto roles = roleNames.keys();
    auto maxIt = std::max_element(roles.cbegin(), roles.cend());

    m_submodelRole = maxIt == roles.cend() ? 0 : *maxIt + 1;
    roleNames.insert(m_submodelRole, m_submodelRoleName.toUtf8());

    m_roleNames = std::move(roleNames);
    m_rolesInitialized = true;
}

void GroupingModel::initSubmodelRole()
{
    auto groupingRole = m_roleNames.keys(m_groupingRoleName.toUtf8());

    if (!groupingRole.isEmpty())
        m_groupingRole = groupingRole.first();
    else
        m_groupingRole.reset();

    if (!m_groupingRole && !m_groupingRoleName.isEmpty())
        qWarning().nospace() << "GroupingModel: grouping role "
                             << m_groupingRoleName
                             << " not found in the source model";
}

// Checks if after changing grouping values of the given source rows, the current
// division of those rows and their neighbours into groups is no longer valid.
bool GroupingModel::isRegroupingNeeded(int first, int last) const
{
    const int count = m_entries.size();

    for (int i = std::max(first, 1); i <= std::min(last + 1, count - 1); i++) {
        const bool sameGroup = m_entries[i - 1].submodel == m_entries[i].submodel;
        const bool sameValue = ::data(sourceModel(), i - 1, *m_groupingRole)
                == ::data(sourceModel(), i, *m_groupingRole);

        if (sameGroup != sameValue)
            return true;
    }

    return false;
}

/*
    Data of the group come from its first row. Notifies that it's a different row
    now, the grouping role and the submodel remain the same.
*/
void GroupingModel::emitFirstRowChanged(int submodel)
{
    auto roles = m_roleNames.keys();
    roles.removeOne(m_submodelRole);
    roles.removeOne(*m_groupingRole);

    const auto idx = index(submodel, 0);
    emit dataChanged(idx, idx, roles);
}

void GroupingModel::connectSignals(QAbstractItemModel* model)
{
    connect(model, &QAbstractItemModel::rowsInserted, this,
            [this, model](const QModelIndex& parent, int first, int last) {
        if (parent.isValid())
            return;

        Q_ASSERT(first >= 0);
        Q_ASSERT(last >= 0);

        if (!m_rolesInitialized) {
            initRoles();
            initSubmodelRole(); // check order
        }

        if (!m_groupingRole)
            return;

        auto insertCount = last - first + 1;
        Q_ASSERT(insertCount > 0);

        std::optional<QVariant> previousGroupingValue;

        if (first - 1 >= 0)
            previousGroupingValue = ::data(model, first - 1, *m_groupingRole);

        std::optional<QVariant> nextGroupingValue;

        if (static_cast<std::size_t>(last + 1) < m_entries.size() + insertCount)
            nextGroupingValue = ::data(model, last + 1, *m_groupingRole);

        int currentFirst = first;
        int currentLast = last;

        int appendToPrevious = 0;
        int appendToNext = 0;

        // count data belonging to the previous group
        while (previousGroupingValue
               && currentFirst <= currentLast
               && ::data(model, currentFirst, *m_groupingRole) == *previousGroupingValue) {
            currentFirst++;
            appendToPrevious++;
        }

        // count data belonging to the following group
        while (nextGroupingValue
               && currentLast >= currentFirst
               && ::data(model, currentLast, *m_groupingRole) == *nextGroupingValue) {
            currentLast--;
            appendToNext++;
        }

        int toNewGroups = insertCount - appendToPrevious - appendToNext;
        int toRemove = 0;

        // shift indexes to indicate old items for rowsAboutToBe* signals
        for (std::size_t i = first; i < m_entries.size(); i++)
            m_entries[i].sourceIndex += last - first + 1;

        if (toNewGroups > 0 && previousGroupingValue && nextGroupingValue
                && previousGroupingValue == nextGroupingValue) {

            int submodelIndex = m_entries[first - 1].submodel;
            RangeModel* submodel = m_submodels[submodelIndex].get();

            toRemove = submodel->rowCount() - m_entries[first - 1].submodelIndex - 1;

            submodel->beginRemoveRows({}, m_entries[first - 1].submodelIndex + 1,
                    submodel->rowCount() - 1);
            submodel->to() -= toRemove;
            submodel->endRemoveRows();

            toNewGroups += toRemove + appendToNext;
            appendToNext = 0;
        }

        RangeModel* previousModel = nullptr;
        RangeModel* nextModel = nullptr;

        if (appendToPrevious) {
            const Entry& entry = m_entries[first - 1];
            int submodel = entry.submodel;
            int offset = entry.submodelIndex + 1;

            previousModel = m_submodels[submodel].get();
            previousModel->beginInsertRows({}, offset, appendToPrevious + offset - 1);
        }

        // prepare new entries

        QVariant previousVal;
        std::vector<std::pair<int, int>> pairs;

        int baseline = first + appendToPrevious;

        for (int i = baseline; i < baseline + toNewGroups; i++) {

            Q_ASSERT(m_groupingRole);

            auto val = sourceModel()->data(sourceModel()->index(i, 0), *m_groupingRole);

            if (val != previousVal || pairs.empty())
                pairs.emplace_back(i, i);
            else
                pairs.back().second++;

            previousVal = val;
        }

        std::vector<std::unique_ptr<RangeModel>> newSubmodels;

        std::transform(pairs.cbegin(), pairs.cend(), std::back_inserter(newSubmodels),
                       [this] (auto& entry) {
            return std::make_unique<RangeModel>(sourceModel(), m_entries, entry.first, entry.second);
        });

        if (newSubmodels.size()) {
            int offset = first == 0 ? 0 : m_entries[first - 1].submodel + 1;
            beginInsertRows({}, offset, offset + newSubmodels.size() - 1);
        }

        if (appendToNext) {
            Q_ASSERT(static_cast<std::size_t>(first) < m_entries.size());

            int submodel = m_entries[first].submodel;

            Q_ASSERT(static_cast<std::size_t>(submodel) < m_submodels.size());

            nextModel = m_submodels[submodel].get();
            nextModel->beginInsertRows({}, 0, appendToNext - 1);
        }

        // ADJUST STRUCTURES

        if (appendToPrevious) {
            previousModel->to() += appendToPrevious;

            const Entry& entry = m_entries[first - 1];
            int submodel = entry.submodel;

            for (std::size_t i = submodel + 1; i < m_submodels.size(); i++)
                m_submodels[i]->shift(appendToPrevious);
        }

        if (newSubmodels.size()) {
            int offset = first == 0 ? 0 : m_entries[first - 1].submodel + 1;

            m_submodels.insert(m_submodels.begin() + offset,
                               std::make_move_iterator(newSubmodels.begin()),
                               std::make_move_iterator(newSubmodels.end()));

            for (std::size_t i = offset + newSubmodels.size(); i < m_submodels.size(); i++)
                m_submodels[i]->shift(toNewGroups - toRemove);
        }

        if (appendToNext) {
            nextModel->to() += appendToNext;

            int submodel = m_entries[first].submodel + newSubmodels.size();

            for (std::size_t i = submodel + 1; i < m_submodels.size(); i++)
                m_submodels[i]->shift(appendToNext);
        }

        m_entries.resize(m_entries.size() + insertCount);
        int totalCounter = 0;

        for (std::size_t i = 0; i < m_submodels.size(); i++) {
            RangeModel* model = m_submodels[i].get();
            std::size_t count = model->rowCount();

            for (std::size_t j = 0; j < count; j++) {
                Entry& entry = m_entries[totalCounter];
                entry.submodel = i;
                entry.submodelIndex = j;
                entry.sourceIndex = totalCounter;

                totalCounter++;
            }
        }

        // EMIT SIGNALS
        if (previousModel)
            previousModel->endInsertRows();

        if (newSubmodels.size())
            endInsertRows();

        if (nextModel) {
            nextModel->endInsertRows();

            emitFirstRowChanged(m_entries[last].submodel);
        }
    });

    connect(model, &QAbstractItemModel::rowsAboutToBeRemoved, this,
            [this, model](const QModelIndex& parent, int first, int last) {
        if (parent.isValid())
            return;

        Q_ASSERT(first >= 0);
        Q_ASSERT(last >= 0);

        if (!m_groupingRole)
            return;

        int firstSubmodelToBeRemoved = -1;
        int lastSubmodelToBeRemoved = -1;

        bool mergeRequired = first > 0
                && static_cast<size_t>(last) < m_entries.size() - 1
                && m_entries[first - 1].submodel != m_entries[last + 1].submodel
                && ::data(model, first - 1, *m_groupingRole)
                    == ::data(model, last + 1, *m_groupingRole);

        std::vector<std::tuple<RangeModel*, int, int>> removals;

        for (int i = first; i <= last;) {
            Entry& entry = m_entries[i];

            auto submodel = entry.submodel;
            auto submodelIndex = entry.submodelIndex;

            RangeModel* s = m_submodels[submodel].get();
            auto submodelCount = s->rowCount();

            int remaining = last - i + 1;

            if (submodelIndex == 0 && remaining >= submodelCount) {
                if (firstSubmodelToBeRemoved == -1) {
                    firstSubmodelToBeRemoved = submodel;
                    lastSubmodelToBeRemoved = submodel;
                } else {
                    lastSubmodelToBeRemoved++;
                }
            } else {
                int removeFrom = submodelIndex;
                int removeTo = std::min(removeFrom + remaining, submodelCount) - 1;
                int countToRemove = removeTo - removeFrom + 1;

                if (removeFrom == 0) {
                    if (!mergeRequired) {
                        s->beginRemoveRows({}, removeFrom, removeTo);
                        s->from() = s->from() + countToRemove;
                        s->endRemoveRows();

                        m_firstRowRemoved = true;
                    }
                } else {
                    s->beginRemoveRows({}, removeFrom, removeTo);
                    s->to() = s->to() - countToRemove;

                    Q_ASSERT(m_pendingRemovalSubmodel == nullptr);

                    // removing tail of the submodel
                    if (removeTo == submodelCount - 1)
                        s->endRemoveRows();
                    // removing from the middle, must be deferred to keep correct
                    // intermediate state
                    else
                        m_pendingRemovalSubmodel = s;
                }
            }

            i += submodelCount - submodelIndex;
        }

        auto mergeCount = 0;

        if (mergeRequired) {
            lastSubmodelToBeRemoved++;

            auto submodelToBeMerged = m_entries[last + 1].submodel;

            mergeCount = m_submodels[submodelToBeMerged]->rowCount()
                    - m_entries[last + 1].submodelIndex;
        }

        if (firstSubmodelToBeRemoved != -1) {
            beginRemoveRows({}, firstSubmodelToBeRemoved, lastSubmodelToBeRemoved);

            m_submodels.erase(m_submodels.begin() + firstSubmodelToBeRemoved,
                              m_submodels.begin() + lastSubmodelToBeRemoved + 1);

            endRemoveRows();
        }

        if (mergeRequired) {
            auto submodel = m_entries[first - 1].submodel;

            RangeModel* s = m_submodels[submodel].get();
            s->beginInsertRows({}, s->rowCount(), s->rowCount() + mergeCount - 1);
            s->to() = s->to() + mergeCount;

            Q_ASSERT(m_pendingMergeSubmodel == nullptr);
            m_pendingMergeSubmodel = s;
        }
    });

    connect(model, &QAbstractItemModel::rowsRemoved, this,
            [this](const QModelIndex& parent, int first, int last) {
        if (!m_groupingRole || parent.isValid())
            return;

        int newSize = m_entries.size() - (last - first + 1);
        m_entries.clear();
        m_entries.reserve(newSize);

        int sourceIndex = 0;

        for (std::size_t i = 0; i < m_submodels.size(); i++) {
            auto s = m_submodels[i].get();
            auto count = s->rowCount();

            s->from() = sourceIndex;
            s->to() = sourceIndex + count - 1;

            for (int j = 0; j < count; j++)
                m_entries.push_back({static_cast<int>(i), j, sourceIndex++});
        }

        if (m_pendingMergeSubmodel) {
            m_pendingMergeSubmodel->endInsertRows();
            m_pendingMergeSubmodel = nullptr;
        }

        if (m_pendingRemovalSubmodel) {
            m_pendingRemovalSubmodel->endRemoveRows();
            m_pendingRemovalSubmodel = nullptr;
        }

        if (m_firstRowRemoved) {
            m_firstRowRemoved = false;
            emitFirstRowChanged(m_entries[first].submodel);
        }

        Q_ASSERT(m_entries.size() == static_cast<std::size_t>(newSize));
    });

    connect(model, &QAbstractItemModel::dataChanged, this, [this, model] (
            const QModelIndex& topLeft, const QModelIndex& bottomRight,
            const auto& roles) {

        if (!topLeft.isValid() || !bottomRight.isValid() || !m_groupingRole
                || topLeft.parent().isValid())
            return;

        auto sourceFirst = topLeft.row();
        auto sourceLast = bottomRight.row();

        if ((roles.isEmpty() || roles.contains(*m_groupingRole))
                && isRegroupingNeeded(sourceFirst, sourceLast)) {
            beginResetModel();
            endResetModel();
            return;
        }

        auto destFirst = m_entries.at(sourceFirst).submodel;
        auto destLast = m_entries.at(sourceLast).submodel;

        // internal models
        int changeSize = sourceLast - sourceFirst + 1;
        int offset = m_entries.at(sourceFirst).submodelIndex;

        for (auto i = destFirst; i <= destLast; i++) {
            auto submodel = m_submodels[i].get();
            auto sumodelChangeSize = std::min(changeSize,
                                              submodel->rowCount() - offset);

            emit submodel->dataChanged(submodel->index(offset),
                                       submodel->index(offset + sumodelChangeSize - 1),
                                       roles);

            changeSize -= sumodelChangeSize;
            offset = 0;
        }

        // external model
        if (m_entries.at(sourceFirst).submodelIndex > 0)
            destFirst++;

        if (destLast < destFirst)
            return;

        const QVector<int>& rolesAligned = roles.isEmpty()
                ? model->roleNames().keys().toVector()
                : roles;

        emit this->dataChanged(this->index(destFirst), this->index(destLast),
                               rolesAligned);
    });

    connect(model, &QAbstractItemModel::rowsAboutToBeMoved, this,
            [this](const QModelIndex& sourceParent, int, int,
                   const QModelIndex& destinationParent) {
        if (!sourceParent.isValid() || !destinationParent.isValid())
            this->beginResetModel();
    });

    connect(model, &QAbstractItemModel::rowsMoved, this,
            [this](const QModelIndex& sourceParent, int, int,
                   const QModelIndex& destinationParent) {
        if (!sourceParent.isValid() || !destinationParent.isValid())
            this->endResetModel();
    });

    connect(model, &QAbstractItemModel::modelAboutToBeReset, this, [this] {
        this->beginResetModel();
    });

    connect(model, &QAbstractItemModel::modelReset, this, [this] {
        this->endResetModel();
    });

    connect(model, &QAbstractItemModel::layoutAboutToBeChanged, this, [this] {
        this->beginResetModel();
    });

    connect(model, &QAbstractItemModel::layoutChanged, this, [this] {
        this->endResetModel();
    });

    // Other objects using that model (e.g. proxies) may not know yet that it's
    // destroyed, notifying immediately may lead to accessing it via them.
    connect(model, &QObject::destroyed, this, [this] {
        // replaced in the meantime
        if (sourceModel() != nullptr)
            return;

        beginResetModel();
        endResetModel();
    }, Qt::QueuedConnection);
}

} // namespace qtmt

#include "groupingmodel.moc"
