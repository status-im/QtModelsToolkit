#include "qtmodelstoolkit/modelquery.h"

#include <QAbstractItemModel>
#include <QDebug>
#include <QQmlEngine>

namespace qtmt {

/*!
    \qmltype ModelQuery
    \inherits QObject
    \inqmlmodule QtModelsToolkit
    \ingroup Utilities
    \brief Set of methods for querying QAbstractItemModel-based models.
*/
ModelQuery::ModelQuery(QObject* parent)
    : QObject(parent)
{
}

/*!
    \qmlmethod bool ModelQuery::isModel(var obj)

    Returns true if \a obj is a model based on \c QAbstractItemModel.
*/
bool ModelQuery::isModel(const QVariant &obj) const
{
    if (!obj.canConvert<QObject*>())
        return false;

    return qobject_cast<QAbstractItemModel*>(obj.value<QObject*>()) != nullptr;
}

/*!
    \qmlmethod list<string> ModelQuery::roleNames(var model)

    Returns role names of given \a model as a list of strings, in no particular
    order.
*/
QStringList ModelQuery::roleNames(QAbstractItemModel *model) const
{
    if (model == nullptr)
        return {};

    const auto roles = model->roleNames();
    return {roles.cbegin(), roles.cend()};
}

/*!
    \qmlmethod int ModelQuery::roleByName(var model, string roleName)

    Returns number of the role named \a roleName in given \a model or -1 if there
    is no such role.
*/
int ModelQuery::roleByName(QAbstractItemModel* model,
                           const QString &roleName) const
{
    if (model == nullptr)
        return -1;

    return model->roleNames().key(roleName.toUtf8(), -1);
}


/*!
    \qmlmethod object ModelQuery::get(var model, int row)

    Returns values (map role name -> value) for given \a row from a \a model.

    When only some of the roles are needed, it's faster to fetch them one by one,
    giving the role name.
*/
QVariantMap ModelQuery::get(QAbstractItemModel *model, int row) const
{
    QVariantMap map;

    if (model == nullptr)
        return map;

    const auto modelIndex = model->index(row, 0);
    const auto roles = model->roleNames();

    for (auto it = roles.begin(); it != roles.end(); ++it)
        map.insert(it.value(), model->data(modelIndex, it.key()));

    return map;
}

/*!
    \qmlmethod var ModelQuery::get(var model, int row, string roleName)

    Returns value for given \a row and \a roleName from a \a model.
*/
QVariant ModelQuery::get(QAbstractItemModel *model,
                                 int row, const QString &roleName) const
{
    if (auto role = roleByName(model, roleName); role != -1) {
        QVariant value = model->data(model->index(row, 0), role);
        // A QObject* returned to JS from a Q_INVOKABLE (even wrapped in a
        // QVariant) is made destructible by the JS GC unless ownership is
        // explicitly pinned. Role values (e.g. nested list models) stay owned
        // by the source model — pin them so the GC cannot delete them.
        // Objects already under JS ownership are left alone: pinning those
        // would leak them, but the GC may then delete them while the model
        // still refers to them, so surface it. Objects with a parent are never
        // deleted by the GC.
        if (QObject *obj = value.value<QObject *>()) {
            if (QQmlEngine::objectOwnership(obj) == QQmlEngine::JavaScriptOwnership) {
                if (!obj->parent()) {
                    qWarning() << "ModelQuery::get: role" << roleName
                               << "returned JS-owned object" << obj
                               << "- not pinning; the JS GC may delete it while the model still uses it";
                }
            } else {
                QQmlEngine::setObjectOwnership(obj, QQmlEngine::CppOwnership);
            }
        }
        return value;
    }

    return {};
}

/*!
    \qmlmethod int ModelQuery::indexOf(var model, string roleName, var value)

    Returns the index of the first row of \a model with given \a value of the role
    \a roleName or -1 if there is no such row. It uses QAbstractItemModel::match
    method with \c Qt::MatchExactly flag.

    \note \c QAbstractItemModel::match with \c Qt::MatchExactly flag performs
    \c{QVariant}-based matching internally. It means that numbers, booleans and
    strings are converted when compared and e.g. 4 (int) compared to string "4"
    will give a positive result. Values of other different types, e.g. url and
    string, are never equal.
*/
int ModelQuery::indexOf(QAbstractItemModel* model,
                        const QString& roleName, const QVariant& value) const
{
    auto role = roleByName(model, roleName);

    if (role == -1 || model->rowCount() == 0)
        return -1;

    QModelIndexList indexes = model->match(model->index(0, 0), role, value, 1,
                                           Qt::MatchExactly);

    if (indexes.isEmpty())
        return -1;

    return indexes.first().row();
}

/*!
    \qmlmethod var ModelQuery::persistentIndex(var model, int row)

    Returns \c QPersistentModelIndex for a given \a row of a \a model.
*/
QPersistentModelIndex ModelQuery::persistentIndex(QAbstractItemModel* model,
                                                  int row)
{
    if (!model)
        return {};
    return {model->index(row, 0)};
}

/*!
    \qmlmethod bool ModelQuery::contains(var model, string roleName, var value, int mode)

    Checks if \a model contains given \a value for a \a roleName.

    Non-empty strings are compared with values converted to strings. \a mode can
    be \c Qt.CaseSensitive or \c Qt.CaseInsensitive and concerns only that case.
    Any other \a value is compared in the same way as in \l indexOf.
*/
bool ModelQuery::contains(QAbstractItemModel* model, const QString& roleName,
                          const QVariant& value, int mode) const
{
    // Values not convertible to a string (e.g. objects) are converted to an empty
    // one, therefore only non-empty strings can be reliably compared as strings.
    if (value.metaType() != QMetaType::fromType<QString>()
            || value.toString().isEmpty())
        return indexOf(model, roleName, value) != -1;

    Qt::MatchFlags flags = Qt::MatchFixedString; // Qt::CaseInsensitive by default
    if(mode == Qt::CaseSensitive) flags |= Qt::MatchCaseSensitive;

    auto role = roleByName(model, roleName);

    if (role == -1)
        return false;

    const auto indexes = model->match(model->index(0, 0), role, value, 1, flags);
    return !indexes.isEmpty();
}

} // namespace qtmt
