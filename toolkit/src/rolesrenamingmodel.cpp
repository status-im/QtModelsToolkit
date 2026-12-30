#include "qtmodelstoolkit/rolesrenamingmodel.h"

#include <QDebug>

namespace qtmt {

/*!
    \qmltype RolesRenamingModel
    \inherits QIdentityProxyModel
    \inqmlmodule QtModelsToolkit
    \ingroup ProxyModels
    \brief Simple proxy allowing to rename roles according to a provided mapping.

    In the following example original roles \c key and \c title are renamed
    to \c id and \c name, respectively.

    \qml
    RolesRenamingModel {
        id: renamedModel

        sourceModel: sourceModel

        mapping: [
            RoleRename {
                from: "key"
                to: "id"
            },
            RoleRename {
                from: "title"
                to: "name"
            }
        ]
    }
    \endqml

    When the source model is destroyed, the proxy is reset asynchronously, after
    returning to the event loop.
*/

/*!
    \qmltype RoleRename
    \inherits QtObject
    \inqmlmodule QtModelsToolkit
    \ingroup ProxyModelsAssociated
    \brief Defines name mapping for a single role within \l {RolesRenamingModel}.

    This helper component allows specify name of existing role (old name) and
    the new name which will be exposed from \l {RolesRenamingModel}.
*/

RoleRename::RoleRename(QObject* parent)
    : QObject{parent}
{
}

void RoleRename::setFrom(const QString& from)
{
    if (m_from == from)
        return;

    if (!m_from.isEmpty()) {
        qWarning() << "RoleRename: property \"from\" is intended to be "
                      "initialized once and not changed!";
        return;
    }

    m_from = from;
    emit fromChanged();
}

/*!
    \qmlproperty string RoleRename::from

    This property specifies the role name exising in the source model that is
    intended to be renamed.
*/
const QString& RoleRename::from() const
{
    return m_from;
}

void RoleRename::setTo(const QString& to)
{
    if (m_to == to)
        return;

    if (!m_to.isEmpty()) {
        qWarning() << "RoleRename: property \"to\" is intended to be "
                      "initialized once and not changed!";
        return;
    }

    m_to = to;
    emit toChanged();
}

/*!
    \qmlproperty string RoleRename::to

    This property specifies the new name for the role.
*/
const QString& RoleRename::to() const
{
    return m_to;
}

RolesRenamingModel::RolesRenamingModel(QObject* parent)
    : QIdentityProxyModel{parent}
{
}

/*!
    \qmlproperty list<RoleName> RolesRenamingModel::mapping

    This property holds the mapping as a list of \l RoleRename objects.
*/
QQmlListProperty<RoleRename> RolesRenamingModel::mapping()
{
    QQmlListProperty<RoleRename> list(this, &m_mapping);

    list.replace = nullptr;
    list.clear = nullptr;
    list.removeLast = nullptr;

    list.append = [](auto listProperty, auto element) {
        RolesRenamingModel* model = qobject_cast<RolesRenamingModel*>(
                    listProperty->object);

        if (model->m_rolesFetched) {
            qWarning() << "RolesRenamingModel: role names mapping cannot be "
                          "modified after fetching role names!";
            return;
        }

        // e.g. conditional element evaluated to null
        if (element == nullptr)
            return;

        model->m_mapping.append(element);
        model->invalidateRoleNames();

        // names may be set later, e.g. when defined via bindings
        connect(element, &RoleRename::fromChanged,
                model, &RolesRenamingModel::invalidateRoleNames);
        connect(element, &RoleRename::toChanged,
                model, &RolesRenamingModel::invalidateRoleNames);

        connect(element, &QObject::destroyed, model, [model, element] {
            model->m_mapping.removeAll(element);

            // role names already provided to consumers stay unchanged
            if (model->m_roleNames.isEmpty())
                model->invalidateRoleNames();
        });
    };

    return list;
}

void RolesRenamingModel::setSourceModel(QAbstractItemModel* model)
{
    if (sourceModel() == model)
        return;

    if (sourceModel() != nullptr)
        disconnect(sourceModel(), &QObject::destroyed, this, nullptr);

    if (model != nullptr) {
        // Other users of that model may not know yet that it's destroyed, notifying
        // immediately may lead to accessing it via them.
        connect(model, &QObject::destroyed, this, [this] {
            // replaced in the meantime
            if (sourceModel() != nullptr)
                return;

            beginResetModel();
            endResetModel();
        }, Qt::QueuedConnection);
    }

    QIdentityProxyModel::setSourceModel(model);
}

QHash<int, QByteArray> RolesRenamingModel::roleNames() const
{
    const auto roles = sourceModel() ? sourceModel()->roleNames()
                                     : QHash<int, QByteArray>{};

    // Source's role names may change without any notification (e.g. on first
    // insertion to ListModel) so they need to be compared every time.
    if (roles != m_sourceRoleNames) {
        m_sourceRoleNames = roles;
        m_roleNames = remap(roles);
    }

    return m_roleNames;
}

void RolesRenamingModel::invalidateRoleNames()
{
    m_sourceRoleNames.clear();
    m_roleNames.clear();
}

QHash<int, QByteArray> RolesRenamingModel::remap(
        const QHash<int, QByteArray>& roles) const
{
    if (roles.isEmpty())
        return roles;

    QHash<QString, RoleRename*> renameMap;

    for (const auto rename : m_mapping) {
        if (rename->from().isEmpty() || rename->to().isEmpty()) {
            qWarning().nospace()
                    << "RolesRenamingModel: mapping from " << rename->from()
                    << " to " << rename->to() << " is ignored, both names must "
                       "be set before fetching role names!";
            continue;
        }

        if (renameMap.contains(rename->from())) {
            qWarning().nospace()
                    << "RolesRenamingModel: role " << rename->from()
                    << " is mapped multiple times, the last mapping is used!";
        }

        renameMap.insert(rename->from(), rename);
    }

    QHash<int, QByteArray> remapped;
    remapped.reserve(roles.size());

    QSet<QByteArray> roleNamesSet;
    roleNamesSet.reserve(roles.size());

    for (auto i = roles.cbegin(), end = roles.cend(); i != end; ++i) {
        RoleRename* rename = renameMap.take(i.value());
        QByteArray roleName = rename ? rename->to().toUtf8() : i.value();

        remapped.insert(i.key(), roleName);
        roleNamesSet.insert(roleName);
    }

    if (roles.size() != roleNamesSet.size()) {
        qWarning() << "RolesRenamingModel: model cannot contain duplicated "
                      "role names!";
        return {};
    }

    if (!renameMap.isEmpty()) {
        qWarning().nospace()
                << "RolesRenamingModel: specified source roles not found: "
                << renameMap.keys().join(" ") << "!";
    }

    m_rolesFetched = true;
    return remapped;
}

} // namespace qtmt
