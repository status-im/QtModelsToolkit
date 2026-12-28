#include "qtmodelstoolkit/concatmodel.h"

#include <numeric>

#include <QDebug>

namespace qtmt {

/*!
    \qmltype SourceModel
    \inherits QtObject
    \inqmlmodule QtModelsToolkit
    \ingroup ProxyModelsAssociated
    \brief Wraps arbitrary QAbstractItemModel to be concatenated with other
    models within a \l {ConcatModel}.

    It allows assigning a value of a special marker role in ConcatModel for the
    given model.
*/

/*!
    \qmltype ConcatModel
    \inherits QAbstractListModel
    \inqmlmodule QtModelsToolkit
    \ingroup ProxyModels
    \brief Proxy model concatenating vertically multiple source models.

    It allows concatenating multiple source models, with same roles, partially
    different roles or even totally different roles. The model performs necessary
    roles mapping internally.

    The proxy is similar to \l {QConcatenateTablesProxyModel} but QML-ready,
    performing all necessary role names remapping.

    Roles are established when the first item appears in one of the sources.
    Expected roles can be also declared up-front using expectedRoles property
    (because on first insertion some roles may be not yet available via
    roleNames() on other models).

    A source model is expected to provide either no roles at all, as an empty
    ListModel does, or the complete set of them. Roles added later to the already
    existing ones, without a reset of the source model, are not supported.

    Additionally the model introduces an extra role with a name configurable via
    \l {ConcatModel::markerRoleName}. Value of this role may be set separately
    for each source model in \l {SourceModel} wrapper. This allows to easily
    create inserts between models using \l {ListView}'s sections mechanism.

    \qml
    ListModel {
        id: firstModel

        ListElement { name: "entry 1_1" }
        ListElement { name: "entry 1_2" }
        ListElement { name: "entry 1_3" }
    }

    ListModel {
        id: secondModel

        ListElement {
            name: "entry 1_2"
            key: 1
        }
        ListElement {
            key: 2
            name: "entry 2 _2"
        }
    }

    ConcatModel {
        id: concatModel

        sources: [
            SourceModel {
                model: firstModel
                markerRoleValue: "first_model"
            },
            SourceModel {
                model: secondModel
                markerRoleValue: "second_model"
            }
        ]

        markerRoleName: "which_model"
        expectedRoles: ["key", "name"]
    }
    \endqml
*/

SourceModel::SourceModel(QObject* parent)
    : QObject{parent}
{
}

void SourceModel::setModel(QAbstractItemModel* model)
{
    if (m_model == model)
        return;

    emit modelAboutToBeChanged();

    if (m_model)
        disconnect(m_model, &QObject::destroyed, this, nullptr);

    m_model = model;

    if (m_model) {
        // Other objects using that model (e.g. proxies being other sources of
        // the same ConcatModel) may not know yet that it's destroyed, notifying
        // immediately may lead to accessing it via them.
        connect(m_model, &QObject::destroyed, this, [this] {
            // replaced in the meantime
            if (m_model)
                return;

            emit modelAboutToBeChanged();
            emit modelChanged();
        }, Qt::QueuedConnection);
    }

    emit modelChanged();
}

/*!
    \qmlproperty any SourceModel::model

    The model that will be concatenated with other models within ConcatModel.
    When the model is destroyed, the property is set to null and the
    corresponding rows are removed from ConcatModel asynchronously, after
    returning to the event loop. Until then they are exposed as empty ones.

    Replacing the model during a layout change of any source model, e.g. within
    a handler of its layoutAboutToBeChanged, is not supported.
*/
QAbstractItemModel* SourceModel::model() const
{
    return m_model;
}

void SourceModel::setMarkerRoleValue(const QVariant& markerRoleValue)
{
    if (m_markerRoleValue == markerRoleValue)
        return;

    m_markerRoleValue = markerRoleValue;
    emit markerRoleValueChanged();
}

/*!
    \qmlproperty any SourceModel::markerRoleValue

    The value that will be exposed from the ConcatModel through the role named
    according to \l {ConcatModel::markerRoleName} for the entries coming from
    the model defined in SourceModel::model.
*/
const QVariant& SourceModel::markerRoleValue() const
{
    return m_markerRoleValue;
}


ConcatModel::ConcatModel(QObject* parent)
    : QAbstractListModel{parent}
{
}

/*!
    \qmlproperty list<SourceModel> ConcatModel::sources

    This property holds the list of \l {SourceModel} wrappers. Every wrapper
    holds model which is intended to be concatenated with others within the
    proxy.
*/
QQmlListProperty<SourceModel> ConcatModel::sources()
{
    QQmlListProperty<SourceModel> listProperty(this, &m_sources);

    listProperty.replace = nullptr;
    listProperty.clear = nullptr;
    listProperty.removeLast = nullptr;

    listProperty.append = [](auto listProperty, auto element) {
        auto model = qobject_cast<ConcatModel*>(listProperty->object);

        if (model->m_initialized) {
            qWarning() << "Adding sources dynamically is not supported.";
            return;
        }

        model->m_sources.append(element);
    };

    return listProperty;
}

void ConcatModel::setMarkerRoleName(const QString& markerRoleName)
{
    if (m_markerRoleName == markerRoleName)
        return;

    if (m_markerRoleName != s_defaultMarkerRoleName || m_initialized) {
        qWarning() << "Property \"markerRoleName\" is intended to be "
                      "initialized once before roles initialization and not "
                      "modified later.";
        return;
    }

    m_markerRoleName = markerRoleName;
    emit markerRoleNameChanged();
}

/*!
    \qmlproperty string ConcatModel::markerRoleName

    This property contains the name of an extra role allowing to distinguish
    source models from the delegate level.
*/
const QString& ConcatModel::markerRoleName() const
{
    return m_markerRoleName;
}

void ConcatModel::setExpectedRoles(const QStringList& expectedRoles)
{
    if (m_expectedRoles == expectedRoles)
        return;

    if (!m_expectedRoles.isEmpty()) {
        qWarning() << "Property \"expectedRoles\" is intended "
                      "to be initialized once and not changed!";
        return;
    }

    m_expectedRoles = expectedRoles;
    emit expectedRolesChanged();
}

/*!
    \qmlproperty list<string> ConcatModel::expectedRoles

    This property allows to predefine a set of roles exposed by ConcatModel.
    This is useful when roles are not initially defined for some source models.
    For example, for ListModel, roles are not defined as long as the model is
    empty.
*/
const QStringList& ConcatModel::expectedRoles() const
{
    return m_expectedRoles;
}

void ConcatModel::setPropagateResets(bool propagateResets)
{
    if (m_propagateResets == propagateResets)
        return;

    m_propagateResets = propagateResets;
    emit propagateResetsChanged();
}

/*!
    \qmlproperty bool ConcatModel::propagateResets

    When set to true, model resets on source models result in model reset of
    the ConcatModel. Otherwise model resets of sources are handled as removals
    and insertions. Default is false.
*/
bool ConcatModel::propagateResets() const
{
    return m_propagateResets;
}

/*!
    \qmlmethod int ConcatModel::sourceModelRow(row)

    Returns the row index inside the source model for a given \a row of the
    proxy.
*/
int ConcatModel::sourceModelRow(int row) const
{
    auto source = sourceForIndex(row);
    return source.first != nullptr ? source.second : -1;
}

/*!
    \qmlmethod QAbstractItemModel* ConcatModel::sourceModel(row)

    Returns the source model for a given \a row of the proxy.
*/
QAbstractItemModel* ConcatModel::sourceModel(int row) const
{
    auto source = sourceForIndex(row);
    return source.first != nullptr ? source.first->model() : nullptr;
}

/*!
    \qmlmethod int ConcatModel::fromSourceRow(model, row)

    Returns the row number of the ConcatModel for a given source \a model and
    source model's \a row index.
*/
int ConcatModel::fromSourceRow(const QAbstractItemModel* model, int row) const
{
    if (!m_initialized || model == nullptr || row < 0
            || model->rowCount() <= row)
        return -1;

    auto it = std::find_if(m_sources.cbegin(), m_sources.cend(),
                           [model](auto source) {
        return source->model() == model;
    });

    if (it == m_sources.cend())
        return -1;

    const int sourceIndex = it - m_sources.cbegin();
    const int exposedRow = fromSourceRow(sourceIndex, row);

    return exposedRow == -1 ? -1 : countPrefix(sourceIndex) + exposedRow;
}

int ConcatModel::rowCount(const QModelIndex& parent) const
{
    if (!m_initialized || parent.isValid())
        return 0;

    return rowCountInternal();
}

QVariant ConcatModel::data(const QModelIndex &index, int role) const
{
    auto row = index.row();

    if (row < 0 || row >= rowCount())
        return {};

    int rowCount = 0;

    for (int i = 0; i < m_sources.size(); i++) {
        const int subRowCount = m_rowCounts[i];

        if (rowCount + subRowCount > row) {
            auto source = m_sources[i];

            if (role == m_markerRole)
                return source->markerRoleValue();

            auto model = source->model();

            if (model == nullptr)
                return {};

            auto& mapping = m_rolesMappingToSource[i];
            auto it = mapping.find(role);

            if (it == mapping.end())
                return {};

            return model->data(model->index(toSourceRow(i, row - rowCount), 0),
                               it->second);
        }

        rowCount += subRowCount;
    }

    return {};
}

bool ConcatModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    const auto row = index.row();

    if (row < 0 || row >= rowCount())
        return false;

    const auto source = sourceForIndex(row);
    if (source.first == nullptr)
        return false;

    const auto model = source.first->model();
    if (model == nullptr)
        return false;

    const auto sourcePosition = m_sources.indexOf(source.first);
    if (sourcePosition == -1)
        return false;

    const auto& mapping = m_rolesMappingToSource[sourcePosition];
    const auto it = mapping.find(role);

    if (it == mapping.end())
        return false;

    const auto sourceIndex = model->index(source.second, 0);
    if(!sourceIndex.isValid())
        return false;

    return model->setData(sourceIndex, value, it->second);
}

QHash<int, QByteArray> ConcatModel::roleNames() const
{
    return m_roleNames;
}

void ConcatModel::classBegin()
{
}

void ConcatModel::componentComplete()
{
    if (m_initialized)
        return;

    m_slotsContexts.resize(m_sources.size());

    for (auto i = 0; i < m_sources.size(); i++) {
        SourceModel* source = m_sources[i];

        connect(source, &SourceModel::modelAboutToBeChanged, this,
                [this, i]()
        {
            // Rows would be removed and inserted within the layout change, what
            // consumers are not prepared for.
            if (m_initialized && isLayoutChangeInProgress())
                qWarning() << "ConcatModel: replacing a source model during a "
                              "layout change is not supported.";

            disconnectModelSlots(i);

            // there will be no notification about the end
            if (m_initialized) {
                m_moves[i] = {};
                endSourceLayoutChange(i, NoLayoutChangeHint);
                endSourceReset(i);
            }

            if (auto count = m_rowCounts[i]) {
                auto prefix = countPrefix(i);
                beginRemoveRows({}, prefix, prefix + count - 1);
            }
        });

        connect(source, &SourceModel::modelChanged, this,
                [this, source, i]()
        {
            auto previousRowCount = m_rowCounts[i];

            if (previousRowCount) {
                m_rowCounts[i] = 0;
                endRemoveRows();
            }

            if (m_initialized)
                m_hiddenRows[i] = {};

            auto model = source->model();

            if (model == nullptr)
                return;

            if (!m_initialized) {
                initializeIfNotEmpty();
                connectModelSlots(i, model);
                return;
            }

            auto rowCount = model->rowCount();

            if (rowCount > 0) {
                auto prefix = countPrefix(i);

                beginInsertRows({}, prefix, prefix + rowCount - 1);

                m_rowCounts[i] = rowCount;
                initRolesMapping(i, model);

                endInsertRows();
            } else {
                initRolesMapping(i, model);
            }

            connectModelSlots(i, model);
        });

        connect(source, &SourceModel::markerRoleValueChanged, this,
                [this, i]
        {
            auto count = this->m_rowCounts[i];

            if (count == 0)
                return;

            auto prefix = this->countPrefix(i);

            emit this->dataChanged(this->index(prefix),
                                   this->index(prefix + count - 1),
                                   { this->m_markerRole });
        });
    }

    initAllModelsSlots();
    initializeIfNotEmpty();
}

void ConcatModel::initializeIfNotEmpty(bool asReset)
{
    Q_ASSERT(!m_initialized);

    // Before initialization the model is empty for the consumers, so the
    // sources' granular signals are not forwarded. Once any source has rows,
    // all of them are announced at once.
    fetchRowCounts();

    auto count = rowCountInternal();

    if (count == 0)
        return;

    if (asReset)
        beginResetModel();
    else
        beginInsertRows({}, 0, count - 1);

    initRoles();
    initRolesMapping();
    m_initialized = true;

    if (asReset)
        endResetModel();
    else
        endInsertRows();
}

std::pair<SourceModel*, int> ConcatModel::sourceForIndex(int index) const
{
    if (index < 0 || !m_initialized)
        return {};

    int rowCount = 0;

    for (int i = 0; i < m_sources.size(); i++) {
        const int subRowCount = m_rowCounts[i];

        if (rowCount + subRowCount > index)
            return {m_sources[i], toSourceRow(i, index - rowCount)};

        rowCount += subRowCount;
    }

    return {};
}


void ConcatModel::initRoles()
{
    Q_ASSERT(m_roleNames.empty());
    Q_ASSERT(m_nameRoles.empty());

    m_nameRoles.reserve(m_expectedRoles.size() + 1);

    for (const auto& expectedRoleName : std::as_const(m_expectedRoles))
        m_nameRoles.try_emplace(expectedRoleName.toUtf8(), m_nameRoles.size());

    for (auto sourceModel : std::as_const(m_sources)) {
        auto model = sourceModel->model();

        if (model == nullptr)
            continue;

        auto roleNames = model->roleNames();

        for (auto& role : roleNames)
            m_nameRoles.try_emplace(role, m_nameRoles.size());
    }

    auto it = m_nameRoles.try_emplace(m_markerRoleName.toUtf8(),
                                      m_nameRoles.size()).first;
    m_markerRole = it->second;

    m_roleNames.reserve(m_nameRoles.size());

    for (const auto& [name, role] : m_nameRoles)
        m_roleNames.insert(role, name);
}

void ConcatModel::initRolesMapping(int index, QAbstractItemModel* model)
{
    Q_ASSERT(model != nullptr);

    auto roleNames = model->roleNames();
    auto rowCount = model->rowCount();

    std::unordered_map<int, int> fromSource;
    std::unordered_map<int, int> toSource;

    for (auto i = roleNames.cbegin(), end = roleNames.cend(); i != end; ++i) {
        auto it = std::as_const(m_nameRoles).find(i.value());

        if (it == m_nameRoles.cend())
            continue;

        auto globalRole = it->second;

        fromSource.insert({i.key(), globalRole});
        toSource.insert({globalRole, i.key()});
    }

    bool initialized = !roleNames.empty() || rowCount > 0;

    m_rolesMappingFromSource[index] = std::move(fromSource);
    m_rolesMappingToSource[index] = std::move(toSource);
    m_rolesMappingInitializationFlags[index] = initialized;
}

void ConcatModel::initRolesMapping()
{
    Q_ASSERT(m_rolesMappingFromSource.empty());
    Q_ASSERT(m_rolesMappingToSource.empty());
    Q_ASSERT(m_rolesMappingInitializationFlags.empty());

    m_rolesMappingFromSource.resize(m_sources.size());
    m_rolesMappingToSource.resize(m_sources.size());
    m_rolesMappingInitializationFlags.resize(m_sources.size(), false);

    for (auto i = 0; i < m_sources.size(); ++i) {
        auto sourceModelWrapper = m_sources[i];
        auto sourceModel = sourceModelWrapper->model();

        if (sourceModel == nullptr)
            continue;

        initRolesMapping(i, sourceModel);
    }
}

void ConcatModel::initAllModelsSlots()
{
    for (auto sourceIndex = 0; sourceIndex < m_sources.size(); ++sourceIndex) {
        auto sourceModelWrapper = m_sources[sourceIndex];
        auto sourceModel = sourceModelWrapper->model();

        if (sourceModel)
            connectModelSlots(sourceIndex, sourceModel);
    }
}

// Sources may share the same underlying model (directly or via other proxies).
// In that case they are changed at the same time and their notifications are
// interleaved, e.g. rowsAboutToBeRemoved is emitted for all of them first, then
// rowsRemoved for all of them. Every operation started on ConcatModel has to be
// completed before starting the next one, therefore insertions, removals, moves
// and resets are not split between the source's "about to be" signal and the
// subsequent one.
void ConcatModel::connectModelSlots(int index, QAbstractItemModel *model)
{
    // The same model may be used by multiple sources, separate context allows to
    // disconnect only the given one.
    m_slotsContexts[index] = std::make_unique<QObject>();
    const auto context = m_slotsContexts[index].get();

    connect(model, &QAbstractItemModel::rowsAboutToBeInserted, context,
            [this, index](const QModelIndex& parent, int first, int last)
    {
        if (!m_initialized || parent.isValid())
            return;

        // Insertion is notified in rowsInserted, until then new rows must not
        // be visible.
        m_hiddenRows[index] = { first, last - first + 1 };
    });

    connect(model, &QAbstractItemModel::rowsInserted, context,
            [this, model, index](const QModelIndex& parent, int first, int last)
    {
        if (parent.isValid())
            return;

        if (!m_initialized) {
            initializeIfNotEmpty();
            return;
        }

        // Initialized by another source after the rows were inserted but before
        // this notification, rows are already exposed.
        if (m_rowCounts[index] == model->rowCount()) {
            m_hiddenRows[index] = {};
            return;
        }

        if (!m_rolesMappingInitializationFlags[index])
            initRolesMapping(index, model);

        auto prefix = this->countPrefix(index);
        this->beginInsertRows({}, first + prefix, last + prefix);

        m_rowCounts[index] += last - first + 1;
        m_hiddenRows[index] = {};

        this->endInsertRows();
    });

    connect(model, &QAbstractItemModel::rowsAboutToBeRemoved, context,
            [this, index](const QModelIndex& parent, int first, int last)
    {
        if (!m_initialized || parent.isValid())
            return;

        auto prefix = this->countPrefix(index);
        this->beginRemoveRows({}, first + prefix, last + prefix);

        // Rows are still present in the source model but not exposed anymore
        m_rowCounts[index] -= last - first + 1;
        m_hiddenRows[index] = { first, last - first + 1 };

        this->endRemoveRows();
    });

    connect(model, &QAbstractItemModel::rowsRemoved, context,
            [this, index](const QModelIndex& parent)
    {
        if (!m_initialized || parent.isValid())
            return;

        m_hiddenRows[index] = {};
    });

    connect(model, &QAbstractItemModel::rowsAboutToBeMoved, context,
            [this, model, index](
                const QModelIndex& sourceParent, int sourceStart, int sourceEnd,
                const QModelIndex& destinationParent, int destinationRow)
    {
        if (!m_initialized || sourceParent.isValid()
                || destinationParent.isValid())
            return;

        m_moves[index] = { sourceStart, sourceEnd, destinationRow,
                           model->index(sourceStart, 0), false };

        // Moves can't be notified during the layout change, must be a part of it
        if (isLayoutChangeInProgress())
            m_layoutChanges[index].inProgress = true;
    });

    connect(model, &QAbstractItemModel::rowsMoved, context,
            [this, index](const QModelIndex& sourceParent, int, int,
                          const QModelIndex& destinationParent)
    {
        if (!m_initialized)
            return;

        if (sourceParent.isValid() || destinationParent.isValid()) {
            // Moved between the top level and a nested one
            if (sourceParent.isValid() != destinationParent.isValid())
                replaceSourceRows(index);
            return;
        }

        if (m_layoutChanges[index].inProgress) {
            endSourceLayoutChange(index, NoLayoutChangeHint);
            return;
        }

        // Initialized by another source during that move, the current order is
        // already exposed.
        if (!m_moves[index].isPending())
            return;

        // Other sources being moved share the same underlying model, they must
        // be exposed with the previous order until their moves are notified.
        for (auto& move : m_moves)
            move.sharedModelMoved = move.isPending();

        const auto move = m_moves[index];
        const auto prefix = this->countPrefix(index);

        const auto valid = this->beginMoveRows(
                    {}, move.first + prefix, move.last + prefix,
                    {}, move.destination + prefix);

        m_moves[index] = {};

        if (valid)
            this->endMoveRows();
    });

    connect(model, &QAbstractItemModel::layoutAboutToBeChanged, context,
            [this, index](const QList<QPersistentModelIndex>& /*parents*/,
                          LayoutChangeHint hint)
    {
        if (m_initialized)
            beginSourceLayoutChange(index, hint);
    });

    connect(model, &QAbstractItemModel::layoutChanged, context,
            [this, model, index](const QList<QPersistentModelIndex>& /*parents*/,
                                 LayoutChangeHint hint)
    {
        if (!m_initialized) {
            initializeIfNotEmpty();
            return;
        }

        if (m_layoutChanges[index].inProgress) {
            endSourceLayoutChange(index, hint);
            return;
        }

        // Initialized by another source during that layout change. Proxies like
        // QSortFilterProxyModel could still report the previous row count then.
        if (m_rowCounts[index] != model->rowCount())
            replaceSourceRows(index);
    });

    connect(model, &QAbstractItemModel::modelAboutToBeReset, context, [this, index]
    {
        if (!m_initialized)
            return;

        if (m_propagateResets) {
            beginSourceReset(index);
            return;
        }

        auto currentCount = m_rowCounts[index];

        if (currentCount == 0)
            return;

        auto prefix = this->countPrefix(index);
        this->beginRemoveRows({}, prefix, prefix + currentCount - 1);
        m_rowCounts[index] = 0;
        this->endRemoveRows();
    });

    connect(model, &QAbstractItemModel::modelReset, context, [this, index]
    {
        if (!m_initialized) {
            initializeIfNotEmpty(m_propagateResets);
        } else {
            if (m_propagateResets || m_resetsInProgress[index]) {
                // not started if initialized in the meantime by another source
                if (!m_resetsInProgress[index])
                    beginSourceReset(index);

                endSourceReset(index);
            } else {
                // Rows are already removed in modelAboutToBeReset unless the
                // model was initialized in the meantime by another source.
                replaceSourceRows(index);
            }
        }
    });

    connect(model, &QAbstractItemModel::dataChanged, context,
            [this, index](auto& topLeft, const auto& bottomRight, auto& roles)
    {
        if (!m_initialized || topLeft.parent().isValid())
            return;

        // Rows of the source model may differ from the exposed ones when the
        // change is made within a handler of another change. Not exposed rows
        // are skipped, their content is read when they are inserted.
        const auto [first, last] = fromSourceRows(index, topLeft.row(),
                                                  bottomRight.row());
        if (first == -1)
            return;

        auto prefix = this->countPrefix(index);
        auto rolesMapped = mapFromSourceRoles(index, roles);

        // Empty roles in the source's signal means that all roles may have
        // changed, it must be distinguished from lack of exposed roles.
        if (rolesMapped.empty() && !roles.empty())
            return;

        emit this->dataChanged(this->index(prefix + first),
                               this->index(prefix + last),
                               rolesMapped);
    });
}

void ConcatModel::disconnectModelSlots(int index)
{
    m_slotsContexts[index].reset();
}

// Returns position of the given row after the move
int ConcatModel::Move::map(int row) const
{
    const auto count = last - first + 1;

    if (row >= first && row <= last)
        return destination > last ? row + destination - last - 1
                                  : row + destination - first;

    if (row > last && row < destination)
        return row - count;

    if (row >= destination && row < first)
        return row + count;

    return row;
}

ConcatModel::Move ConcatModel::Move::inverted() const
{
    const auto count = last - first + 1;

    if (destination > last)
        return { destination - count, destination - 1, first, {}, false };

    return { destination, destination + count - 1, last + 1, {}, false };
}

bool ConcatModel::isLayoutChangeInProgress() const
{
    return std::any_of(m_layoutChanges.cbegin(), m_layoutChanges.cend(),
                       [](const auto& change) { return change.inProgress; });
}

void ConcatModel::beginSourceLayoutChange(int sourceIndex, LayoutChangeHint hint)
{
    if (!isLayoutChangeInProgress()) {
        emit layoutAboutToBeChanged({}, hint);

        // Moves can't be notified during the layout change, must be a part of it
        for (auto i = 0; i < m_sources.size(); ++i) {
            if (m_moves[i].isPending())
                m_layoutChanges[i].inProgress = true;
        }
    }

    auto& change = m_layoutChanges[sourceIndex];
    change.inProgress = true;

    // Indexes are already stored, layout of that source changes again before the
    // end of the layout change of another one.
    if (change.pending)
        return;

    change.pending = true;

    const auto model = m_sources[sourceIndex]->model();
    const auto prefix = countPrefix(sourceIndex);
    const auto count = m_rowCounts[sourceIndex];

    const auto persistentIndexes = persistentIndexList();

    for (const QModelIndex& index : persistentIndexes) {
        if (index.row() < prefix || index.row() >= prefix + count)
            continue;

        const auto sourceModelIndex = model->index(index.row() - prefix,
                                                   index.column());
        Q_ASSERT(sourceModelIndex.isValid());

        change.proxyIndexes << index;
        change.sourceIndexes << sourceModelIndex;
    }
}

void ConcatModel::endSourceLayoutChange(int sourceIndex, LayoutChangeHint hint)
{
    if (!m_layoutChanges[sourceIndex].inProgress)
        return;

    m_layoutChanges[sourceIndex].inProgress = false;

    if (isLayoutChangeInProgress())
        return;

    // The hint describes a change of a single source, not combined changes
    const auto isPending = [](const auto& change) { return change.pending; };
    const auto isMoved = [](const auto& move) { return move.isPending(); };

    if (std::count_if(m_layoutChanges.cbegin(), m_layoutChanges.cend(), isPending) > 1
            || std::any_of(m_moves.cbegin(), m_moves.cend(), isMoved))
        hint = NoLayoutChangeHint;

    const auto persistentIndexes = persistentIndexList();
    const auto previousCounts = m_rowCounts;

    // Row counts may change along with the layout change
    for (auto i = 0; i < m_sources.size(); ++i) {
        if (!m_layoutChanges[i].pending)
            continue;

        const auto model = m_sources[i]->model();
        m_rowCounts[i] = model ? model->rowCount() : 0;

        // Roles may appear along with the first rows, as on insertion
        if (model && !m_rolesMappingInitializationFlags[i])
            initRolesMapping(i, model);
    }

    QModelIndexList from, to;
    from.reserve(persistentIndexes.size());
    to.reserve(persistentIndexes.size());

    int previousPrefix = 0;
    int prefix = 0;

    for (auto i = 0; i < m_sources.size(); ++i) {
        auto& change = m_layoutChanges[i];

        for (auto j = 0; j < change.proxyIndexes.size(); ++j) {
            const auto& sourceModelIndex = change.sourceIndexes.at(j);

            from << change.proxyIndexes.at(j);
            to << (sourceModelIndex.isValid()
                   ? index(prefix + sourceModelIndex.row(),
                           sourceModelIndex.column())
                   : QModelIndex{});
        }

        // Rows of sources with no layout change are only moved or shifted
        const auto move = m_moves[i];

        if (!change.pending && (move.isPending() || prefix != previousPrefix)) {
            for (const QModelIndex& persistentIndex : persistentIndexes) {
                const auto row = persistentIndex.row() - previousPrefix;

                if (row < 0 || row >= previousCounts[i])
                    continue;

                from << persistentIndex;
                to << index(prefix + (move.isPending() ? move.map(row) : row),
                            persistentIndex.column());
            }
        }

        change = {};
        m_moves[i] = {};

        previousPrefix += previousCounts[i];
        prefix += m_rowCounts[i];
    }

    changePersistentIndexList(from, to);

    emit layoutChanged({}, hint);
}

// Removes all exposed rows of the given source and inserts the current ones
void ConcatModel::replaceSourceRows(int sourceIndex)
{
    const auto model = m_sources[sourceIndex]->model();
    const auto prefix = countPrefix(sourceIndex);

    if (const auto previousCount = m_rowCounts[sourceIndex]) {
        beginRemoveRows({}, prefix, prefix + previousCount - 1);
        m_rowCounts[sourceIndex] = 0;
        endRemoveRows();
    }

    initRolesMapping(sourceIndex, model);

    if (const auto count = model->rowCount()) {
        beginInsertRows({}, prefix, prefix + count - 1);
        m_rowCounts[sourceIndex] = count;
        endInsertRows();
    }
}

void ConcatModel::beginSourceReset(int sourceIndex)
{
    const auto inProgress = std::find(m_resetsInProgress.cbegin(),
                                      m_resetsInProgress.cend(), true)
            != m_resetsInProgress.cend();

    if (!inProgress)
        beginResetModel();

    m_resetsInProgress[sourceIndex] = true;
}

void ConcatModel::endSourceReset(int sourceIndex)
{
    if (!m_resetsInProgress[sourceIndex])
        return;

    const auto model = m_sources[sourceIndex]->model();

    if (model != nullptr)
        initRolesMapping(sourceIndex, model);

    m_rowCounts[sourceIndex] = model ? model->rowCount() : 0;
    m_resetsInProgress[sourceIndex] = false;

    const auto inProgress = std::find(m_resetsInProgress.cbegin(),
                                      m_resetsInProgress.cend(), true)
            != m_resetsInProgress.cend();

    if (!inProgress)
        endResetModel();
}

int ConcatModel::rowCountInternal() const
{
    return std::reduce(m_rowCounts.cbegin(), m_rowCounts.cend());
}

// Maps row exposed by the given source to the row of the source model. They
// differ when the source model contains rows which are not exposed (being
// removed or just inserted, but not notified yet) or when the rows are moved,
// but not notified yet.
int ConcatModel::toSourceRow(int sourceIndex, int row) const
{
    // exposed with the previous order until the move is notified
    if (m_moves[sourceIndex].isDone())
        return m_moves[sourceIndex].map(row);

    const auto& hidden = m_hiddenRows[sourceIndex];

    if (hidden.count == 0 || row < hidden.first)
        return row;

    const auto model = m_sources[sourceIndex]->model();

    // hidden rows are not in the source model yet or already
    if (model == nullptr || model->rowCount() == m_rowCounts[sourceIndex])
        return row;

    return row + hidden.count;
}

// Reverse of toSourceRow(), returns -1 for rows which are not exposed
int ConcatModel::fromSourceRow(int sourceIndex, int row) const
{
    const auto& move = m_moves[sourceIndex];
    const auto& hidden = m_hiddenRows[sourceIndex];
    const auto count = m_rowCounts[sourceIndex];

    if (move.isDone()) {
        row = move.inverted().map(row);
    } else if (hidden.count != 0 && row >= hidden.first
               && m_sources[sourceIndex]->model()->rowCount() != count) {
        if (row < hidden.first + hidden.count)
            return -1;

        row -= hidden.count;
    }

    // out of the range e.g. when the source model is being reset
    return row >= 0 && row < count ? row : -1;
}

// Returns the smallest range containing all exposed rows from the given range
// of the source model, { -1, -1 } if there are no such rows.
std::pair<int, int> ConcatModel::fromSourceRows(int sourceIndex, int first,
                                                int last) const
{
    if (m_hiddenRows[sourceIndex].count == 0
            && !m_moves[sourceIndex].isPending()) {
        last = std::min(last, m_rowCounts[sourceIndex] - 1);

        if (first < 0 || first > last)
            return { -1, -1 };

        return { first, last };
    }

    std::pair<int, int> range { -1, -1 };

    for (auto i = first; i <= last; ++i) {
        const auto row = fromSourceRow(sourceIndex, i);

        if (row == -1)
            continue;

        range.first = range.first == -1 ? row : std::min(range.first, row);
        range.second = std::max(range.second, row);
    }

    return range;
}

int ConcatModel::countPrefix(int sourceIndex) const
{
    Q_ASSERT(sourceIndex >= 0 && sourceIndex < m_sources.size());
    return std::reduce(m_rowCounts.cbegin(), m_rowCounts.cbegin() + sourceIndex);
}

void ConcatModel::fetchRowCounts()
{
    m_rowCounts.resize(m_sources.size());
    m_hiddenRows.assign(m_sources.size(), {});
    m_moves.resize(m_sources.size());
    m_layoutChanges.resize(m_sources.size());
    m_resetsInProgress.resize(m_sources.size(), false);

    for (auto i = 0; i < m_sources.size(); ++i) {
        auto sourceModelWrapper = m_sources[i];
        auto sourceModel = sourceModelWrapper->model();

        m_rowCounts[i] = (sourceModel == nullptr) ? 0 : sourceModel->rowCount();
    }
}

QVector<int> ConcatModel::mapFromSourceRoles(
        int sourceIndex, const QVector<int>& sourceRoles) const
{
    QVector<int> mapped;
    if (sourceIndex < 0
        || static_cast<std::size_t>(sourceIndex) >= m_rolesMappingFromSource.size())
        return mapped;

    mapped.reserve(sourceRoles.size());

    auto& mapping = m_rolesMappingFromSource[sourceIndex];

    for (auto role : sourceRoles) {
        auto it = mapping.find(role);

        if (it != mapping.end())
            mapped << it->second;
    }

    return mapped;
}

} // namespace qtmt
