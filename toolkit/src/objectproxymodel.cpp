#include "qtmodelstoolkit/objectproxymodel.h"

#include <QDebug>
#include <QMetaMethod>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlPropertyMap>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QSet>

#include <algorithm>
#include <utility>

namespace qtmt {

namespace {

void setRowValue(QObject* rowData, const QByteArray& name, const QVariant& value)
{
    if (auto map = qobject_cast<QQmlPropertyMap*>(rowData)) {
        map->insert(QString::fromUtf8(name), value);
        return;
    }

    // "var" properties notify also when the same object is assigned again
    if (rowData->property(name) != value)
        rowData->setProperty(name, value);
}

QHash<int, QByteArray> findExpectedRoles(const QHash<int, QByteArray>& roleNames,
                                         const QStringList& expectedRoles)
{
    if (roleNames.isEmpty() || expectedRoles.isEmpty())
        return {};

    QHash<int, QByteArray> expected;

    for (const auto& role : expectedRoles) {
        const auto name = role.toUtf8();
        const auto keys = roleNames.keys(name);

        if (keys.size() == 1) {
            expected.insert(keys.first(), name);
        } else if (keys.isEmpty()) {
            qWarning().nospace() << "ObjectProxyModel: expected role " << role
                                 << " not found!";
        } else {
            qWarning() << "ObjectProxyModel: malformed source model, multiple "
                          "roles found for expected role" << role;
            return {};
        }
    }

    return expected;
}

} // unnamed namespace

/*
    Receiver of notifications from a single row object. With one receiver shared
    by all rows the changed one would have to be identified by QObject::sender(),
    whose cost is linear in the number of connections.
*/
class RowChangeTracker : public QObject
{
    Q_OBJECT

public:
    explicit RowChangeTracker(ObjectProxyModel* model) : m_model(model) {}

    bool takeChanged() { return std::exchange(m_changed, false); }

public slots:
    void onChanged()
    {
        m_changed = true;
        m_model->queueDataChanged();
    }

private:
    ObjectProxyModel* m_model;
    bool m_changed = false;
};

/*!
    \qmltype ObjectProxyModel
    \inherits QIdentityProxyModel
    \inqmlmodule QtModelsToolkit
    \ingroup ProxyModels
    \brief Proxy model using QML delegate to transform source model.

    This proxy creates object from provided delegate component for every row.
    The delegate's instance can access data from source model and expose
    properties as new roles.

    Source data are available in the delegate as properties of the \c model
    object: one for every role listed in \l expectedRoles and additionally
    \c index. Only these properties should be used, the type of the object is an
    implementation detail. In particular, methods of \c QQmlPropertyMap, like
    \c keys(), may not be available.

    When data of the source model change, only values of the roles reported by
    \c dataChanged are updated, therefore the source must report all changed
    roles or none of them, which means that any role may have changed.

    ObjectProxyModel may transform not only plain types but also complex types
    as submodels:

    \qml
    ObjectProxyModel {
        sourceModel: tokensModel

        delegate: SortFilterProxyModel {
            id: delegateRoot

            readonly property int balancesCount: model.balances.ModelCount.count
            readonly property int sum: aggregator.value
            readonly property SortFilterProxyModel balances: this

            sourceModel: model.balances

            filters: ExpressionFilter {
                expression: balance >= thresholdSlider.value
            }

            readonly property SumAggregator aggregator: SumAggregator {
                id: aggregator

                model: delegateRoot
                roleName: "balance"
            }
        }

        exposedRoles: ["balances", "balancesCount", "sum"]
        expectedRoles: ["balances"]
    }
    \endqml

    In this example, submodel "balances" from source model is filtered to keep
    only values higher or equal to a given threshold. Then it's exposed via
    "balances" property, overriding original role. Additionally new roles
    are exposed:
    \list
        \li sum - sum of all balances
        \li balancesCount - row count of the submodel
    \endlist

    When the source model is destroyed, the proxy is reset asynchronously, after
    returning to the event loop.
*/
ObjectProxyModel::ObjectProxyModel(QObject* parent)
    : QIdentityProxyModel{parent}
{
}

ObjectProxyModel::~ObjectProxyModel() = default;

QVariant ObjectProxyModel::data(const QModelIndex& index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};

    const auto propertyIndex = m_exposedRolesMap.value(role, -1);

    if (m_delegate && propertyIndex != -1) {
        const auto proxy = this->proxyObject(index.row());

        if (proxy != nullptr) {
            const auto& exposedProperty = m_exposedProperties[propertyIndex];
            const auto property = findProperty(proxy, exposedProperty);

            // fallback for dynamic properties
            return property.isValid() ? property.read(proxy)
                                      : proxy->property(exposedProperty.name);
        }
    }

    return QIdentityProxyModel::data(index, role);
}

QModelIndexList ObjectProxyModel::match(const QModelIndex& start, int role,
                                        const QVariant& value, int hits,
                                        Qt::MatchFlags flags) const
{
    // QIdentityProxyModel of older Qt versions (e.g. 6.8) searches directly in
    // the source model, which doesn't have values provided by data().
    return QAbstractItemModel::match(start, role, value, hits, flags);
}

void ObjectProxyModel::setSourceModel(QAbstractItemModel* model)
{
    if (sourceModel() == model)
        return;

    if (sourceModel() != nullptr)
        sourceModel()->disconnect(this);

    m_container.setModel(model);

    if (model == nullptr) {
        QIdentityProxyModel::setSourceModel(nullptr);
        return;
    }

    const auto updateAllIndexes = [this] { updateIndexesFrom(0); };
    const auto updateIndexesAfter = [this](const QModelIndex& /*parent*/,
                                           int first) {
        updateIndexesFrom(first);
    };

    connect(model, &QAbstractItemModel::rowsMoved, this, updateAllIndexes);
    connect(model, &QAbstractItemModel::layoutChanged, this, updateAllIndexes);
    connect(model, &QAbstractItemModel::rowsRemoved, this, updateIndexesAfter);
    connect(model, &QAbstractItemModel::rowsInserted, this, updateIndexesAfter);

    connect(model, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex& topLeft,
                const QModelIndex& bottomRight, const auto& roles)
    {
        if (!topLeft.isValid() || !bottomRight.isValid())
            return;

        // Row objects exist only for top-level rows
        if (topLeft.parent().isValid())
            return;

        // Empty list of roles means that any role may have changed.
        const auto isChanged = [&roles](int role) {
            return roles.isEmpty() || roles.contains(role);
        };

        // Setting values may call signal handlers changing roles of the model,
        // the copy keeps the iteration valid.
        const auto expectedRoleNames = m_expectedRoleNames;

        if (std::none_of(expectedRoleNames.keyBegin(),
                         expectedRoleNames.keyEnd(), isChanged))
            return;

        for (auto row = topLeft.row(); row <= bottomRight.row(); row++) {
            auto rowData = m_container[row].rowData;

            if (rowData == nullptr)
                continue;

            const auto sourceIndex = topLeft.sibling(row, 0);

            for (auto it = expectedRoleNames.cbegin();
                 it != expectedRoleNames.cend(); ++it) {
                if (isChanged(it.key()))
                    setRowValue(rowData, it.value(), sourceIndex.data(it.key()));
            }
        }
    });

    // Other users of that model may not know yet that it's destroyed, notifying
    // immediately may lead to accessing it via them.
    connect(model, &QObject::destroyed, this, [this] {
        // replaced in the meantime
        if (sourceModel() != nullptr)
            return;

        beginResetModel();
        endResetModel();
    }, Qt::QueuedConnection);

    // Workaround for QTBUG-57971
    if (model->roleNames().isEmpty())
        connect(model, &QAbstractItemModel::rowsInserted,
                this, &ObjectProxyModel::initRoles);

    QIdentityProxyModel::setSourceModel(model);
}

QHash<int, QByteArray> ObjectProxyModel::roleNames() const
{
    return m_roleNames.isEmpty() && sourceModel() ? sourceModel()->roleNames() : m_roleNames;
}

/*!
    \qmlproperty any ObjectProxyModel::delegate

    This property holds the component created for every row of the source model
    in order to transform the source data in-place, overriding existing roles,
    or/and by exposing new roles.

    The delegate, \l expectedRoles and \l exposedRoles cannot be changed while the
    delegate's instance is being created, e.g. from \c Component.onCompleted. Such
    change is ignored with a warning.
*/
QQmlComponent* ObjectProxyModel::delegate() const
{
    return m_delegate;
}

void ObjectProxyModel::setDelegate(QQmlComponent* delegate)
{
    if (m_delegate == delegate || !isChangeAllowed("delegate"))
        return;

    m_delegate = delegate;
    m_rowDataComponent.reset(); // engine may differ

    // At the previous position there may be a property of the same name, but
    // hidden by the one declared in a derived type.
    for (auto& property : m_exposedProperties)
        property.index = -1;

    releaseRowObjects();

    emit delegateChanged();

    emitAllDataChanged();
}

void ObjectProxyModel::setExpectedRoles(const QStringList& expectedRoles)
{
    if (m_expectedRoles == expectedRoles || !isChangeAllowed("expectedRoles"))
        return;

    resetWithRoles([this, &expectedRoles] { m_expectedRoles = expectedRoles; });

    emit expectedRolesChanged();
}

/*
    Applies the change of roles given as a function, resetting the model if it
    has a source.
*/
void ObjectProxyModel::resetWithRoles(const std::function<void()>& changeRoles)
{
    const bool hasSource = sourceModel() != nullptr;

    if (hasSource)
        beginResetModel();

    releaseRowObjects(); // bound to the previous roles

    changeRoles();

    if (hasSource)
        endResetModel();
}

/*!
    \qmlproperty list<string> ObjectProxyModel::expectedRoles

    This property holds the names of roles that are intended to be available
    within the delegate's instances.
*/
const QStringList& ObjectProxyModel::expectedRoles() const
{
    return m_expectedRoles;
}

void ObjectProxyModel::setExposedRoles(const QStringList& exposedRoles)
{
    if (m_exposedRoles == exposedRoles || !isChangeAllowed("exposedRoles"))
        return;

    resetWithRoles([this, &exposedRoles] {
        m_exposedRoles = exposedRoles;
        m_exposedProperties.clear();

        for (const auto& exposedRole : exposedRoles)
            m_exposedProperties.push_back({ exposedRole.toUtf8() });
    });

    emit exposedRolesChanged();
}

/*!
    \qmlproperty list<string> ObjectProxyModel::exposedRoles

    This property holds the names of roles that are exposed from the model.
    Those names must match names of properties defined in a delegate, as those
    properties are data source of those roles.
*/
const QStringList& ObjectProxyModel::exposedRoles() const
{
    return m_exposedRoles;
}

QObject* ObjectProxyModel::proxyObject(int index) const
{
    if (index < 0 || static_cast<std::size_t>(index) >= m_container.size())
        return nullptr;

    if (const auto& entry = m_container[index]; entry.proxy)
        return entry.proxy.get();

    if (m_delegate == nullptr)
        return nullptr;

    auto creationContext = m_delegate->creationContext();
    if (creationContext != nullptr && !creationContext->isValid())
        return nullptr;

    auto parentContext = creationContext
                             ? creationContext : m_delegate->engine()->rootContext();

    auto context = new QQmlContext(parentContext);
    auto rowData = createRowData(m_delegate->engine());
    rowData->setParent(context);

    auto model = sourceModel();

    QHashIterator i(m_expectedRoleNames);
    while (i.hasNext()) {
        i.next();
        setRowValue(rowData, i.value(),
                    model->data(model->index(index, 0), i.key()));
    }

    setRowValue(rowData, QByteArrayLiteral("index"), index);
    context->setContextProperty(QStringLiteral("model"), rowData);

    QObject* instance = nullptr;

    // the delegate may change the source model
    const QPersistentModelIndex sourceIndex = model->index(index, 0);

    {
        const QScopedValueRollback creating(m_creatingRowObject, true);
        instance = m_delegate->create(context);
    }

    // The context and the row data are owned by the instance, without it
    // nothing else would release them.
    if (instance == nullptr) {
        delete context;
        return nullptr;
    }

    context->setParent(instance);

    // the row is already removed
    if (!sourceIndex.isValid() || sourceIndex.model() != sourceModel()) {
        delete instance;
        return nullptr;
    }

    if (sourceIndex.row() != index)
        setRowValue(rowData, QByteArrayLiteral("index"), sourceIndex.row());

    auto tracker = std::make_unique<RowChangeTracker>(
                const_cast<ObjectProxyModel*>(this));

    static const auto onChangedSlot = RowChangeTracker::staticMetaObject.method(
                RowChangeTracker::staticMetaObject.indexOfSlot("onChanged()"));

    for (const auto& exposedProperty : m_exposedProperties) {
        const auto property = findProperty(instance, exposedProperty);

        if (property.hasNotifySignal())
            connect(instance, property.notifySignal(), tracker.get(), onChangedSlot);
    }

    auto& entry = m_container[sourceIndex.row()];
    entry.proxy.reset(instance);
    entry.rowData = rowData;
    entry.tracker = std::move(tracker);

    return instance;
}

/*
    Creates the object exposed to the delegate as "model". QQmlPropertyMap builds
    its own meta-object in every instance, which dominates memory usage and
    creation time of a row. A QML type generated from role names is compiled once
    and shared by all rows. QQmlPropertyMap is used only for role names that are
    not valid QML property names.
*/
QObject* ObjectProxyModel::createRowData(QQmlEngine* engine) const
{
    if (!m_rowDataComponent) {
        static const QRegularExpression identifier(
                    QStringLiteral("\\A[a-z_][A-Za-z0-9_]*\\z"));

        QSet<QByteArray> names(m_expectedRoleNames.cbegin(),
                               m_expectedRoleNames.cend());
        names.insert(QByteArrayLiteral("index"));

        QByteArray source = "import QtQml 2.15\nQtObject {\n";
        bool valid = true;

        for (const auto& name : std::as_const(names)) {
            valid = valid && identifier.match(QString::fromUtf8(name)).hasMatch();
            source += "property var " + name + "\n";
        }

        source += "}\n";

        m_rowDataComponent = std::make_unique<QQmlComponent>(engine);

        if (valid)
            m_rowDataComponent->setData(source, {});
    }

    if (m_rowDataComponent->isReady()) {
        if (auto object = m_rowDataComponent->create(engine->rootContext()))
            return object;
    }

#if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0)
    return QQmlPropertyMap::create();
#else
    return new QQmlPropertyMap;
#endif
}

void ObjectProxyModel::resetInternalData()
{
    QIdentityProxyModel::resetInternalData();
    updateRoleNames();

    m_dataChangedQueued = false;
}

/*
    Finds the property using the position found previously. All instances of a QML
    component share the same layout, so looking up by name, whose cost grows with
    the number of properties, is usually done only once.
*/
QMetaProperty ObjectProxyModel::findProperty(const QObject* instance,
                                             const ExposedProperty& property)
{
    const auto metaObject = instance->metaObject();
    const auto candidate = metaObject->property(property.index);

    if (candidate.isValid() && property.name == candidate.name())
        return candidate;

    property.index = metaObject->indexOfProperty(property.name);

    return metaObject->property(property.index);
}

void ObjectProxyModel::queueDataChanged()
{
    if (!m_dataChangedQueued) {
        m_dataChangedQueued = true;
        QMetaObject::invokeMethod(this, [this] { emitQueuedDataChanged(); },
                                  Qt::QueuedConnection);
    }
}

void ObjectProxyModel::emitQueuedDataChanged()
{
    m_dataChangedQueued = false;

    if (m_exposedRolesMap.isEmpty())
        return;

    const auto count = std::min(rowCount(), static_cast<int>(m_container.size()));
    int first = -1;
    int last = -1;

    for (int i = 0; i < count; i++) {
        auto& tracker = m_container[i].tracker;

        if (!tracker || !tracker->takeChanged())
            continue;

        if (first == -1)
            first = i;

        last = i;
    }

    if (first == -1)
        return;

    // Single range covering all changed rows instead of a signal per row, to not
    // trigger e.g. sorting in attached proxies multiple times.
    emit dataChanged(index(first, 0), index(last, 0), exposedRoleIds());
}

/*
    Row objects are created on demand, usually when data are read. Changing the
    configuration at that point, e.g. from Component.onCompleted, would mean
    modifying the model in the middle of reading from it.
*/
bool ObjectProxyModel::isChangeAllowed(const char* property) const
{
    if (!m_creatingRowObject)
        return true;

    qWarning().nospace() << "ObjectProxyModel: " << property << " cannot be "
                            "changed while a delegate's instance is being "
                            "created, the change is ignored. Use Qt.callLater() "
                            "to change it later.";
    return false;
}

/*
    Releases objects of all rows, new ones are created on demand. The old objects
    are deleted later because users of the model may refer to them until they are
    notified, and because the caller may be a signal handler of such object.
*/
void ObjectProxyModel::releaseRowObjects()
{
    for (auto& entry : m_container.takeAll()) {
        if (entry.proxy)
            entry.proxy.release()->deleteLater();
    }
}

void ObjectProxyModel::emitAllDataChanged()
{
    auto count = rowCount();

    if (count == 0)
        return;

    if (m_exposedRolesMap.isEmpty())
        return;

    emit dataChanged(index(0, 0), index(count - 1, 0), exposedRoleIds());
}

QVector<int> ObjectProxyModel::exposedRoleIds() const
{
    return { m_exposedRolesMap.keyBegin(), m_exposedRolesMap.keyEnd() };
}

void ObjectProxyModel::initRoles()
{
    disconnect(sourceModel(), &QAbstractItemModel::rowsInserted,
            this, &ObjectProxyModel::initRoles);

    resetInternalData();
}

void ObjectProxyModel::updateRoleNames()
{
    m_roleNames.clear();
    m_exposedRolesMap.clear();
    m_rowDataComponent.reset();

    if (sourceModel() == nullptr)
        return;

    auto roles = sourceModel()->roleNames();

    if (roles.empty())
        return;

    m_expectedRoleNames = findExpectedRoles(roles, m_expectedRoles);

    auto maxRoleKey = *std::max_element(roles.keyBegin(), roles.keyEnd());

    for (std::size_t i = 0; i < m_exposedProperties.size(); i++) {
        const auto& exposedRoleByteArray = m_exposedProperties[i].name;
        auto keys = roles.keys(exposedRoleByteArray);

        if (!keys.empty()) {
            auto key = keys.first();

            m_exposedRolesMap.insert(key, static_cast<int>(i));

            continue;
        }

        auto newRole = ++maxRoleKey;

        roles.insert(newRole, exposedRoleByteArray);
        m_exposedRolesMap.insert(newRole, static_cast<int>(i));
    }

    m_roleNames = roles;
}

void ObjectProxyModel::updateIndexesFrom(int first)
{
    for (auto i = static_cast<std::size_t>(std::max(first, 0));
         i < m_container.size(); i++) {
        auto& entry = m_container[i];

        if (entry.proxy)
            setRowValue(entry.rowData, QByteArrayLiteral("index"),
                        static_cast<int>(i));
    }
}

} // namespace qtmt

#include "objectproxymodel.moc"
