#include "qtmodelstoolkit/modelchangetracker.h"

namespace qtmt {

/*!
    \qmltype ModelChangeTracker
    \inherits QtObject
    \inqmlmodule QtModelsToolkit
    \ingroup Utilities
    \brief Counts changes of a model.

    Values calculated in a binding by reading rows of a model, e.g. using
    \l ModelQuery, are not updated when the model changes. Reading \l revision
    in the same binding makes it re-evaluated on every change:

    \qml
    ModelChangeTracker {
        id: tracker

        model: tokens
    }

    readonly property string firstName: {
        tracker.revision
        return ModelQuery.get(tokens, 0, "name") ?? ""
    }
    \endqml

    For the number of rows only, use \l ModelCount.
*/
ModelChangeTracker::ModelChangeTracker(QObject* parent)
    : QObject(parent)
{
}

/*!
    \qmlproperty model ModelChangeTracker::model

    This property holds the tracked model. Assigning another model doesn't
    change the \l revision.
*/
QAbstractItemModel* ModelChangeTracker::model() const
{
    return m_model;
}

void ModelChangeTracker::setModel(QAbstractItemModel* model)
{
    if (m_model == model)
        return;

    if (m_model)
        disconnect(m_model, nullptr, this, nullptr);

    m_model = model;
    connectModel();

    emit modelChanged();
}

// makes assigning undefined equal to assigning null
void ModelChangeTracker::resetModel()
{
    setModel(nullptr);
}

/*!
    \qmlproperty bool ModelChangeTracker::enabled

    This property holds whether changes are counted. Changes made when it's
    \c false are not counted later. The default is \c true.
*/
bool ModelChangeTracker::enabled() const
{
    return m_enabled;
}

void ModelChangeTracker::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;

    m_enabled = enabled;
    emit enabledChanged();
}

/*!
    \qmlproperty int ModelChangeTracker::revision
    \readonly

    This property holds the number of changes: rows inserted, removed or moved,
    data changed, layout changed, model reset or destroyed.
*/
int ModelChangeTracker::revision() const
{
    return m_revision;
}

/*!
    \qmlmethod void ModelChangeTracker::reset()

    Sets \l revision to 0.
*/
void ModelChangeTracker::reset()
{
    setRevision(0);
}

void ModelChangeTracker::connectModel()
{
    if (!m_model)
        return;

    const auto onChanged = &ModelChangeTracker::onModelContentChanged;

    connect(m_model, &QAbstractItemModel::rowsInserted, this, onChanged);
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, onChanged);
    connect(m_model, &QAbstractItemModel::rowsMoved, this, onChanged);
    connect(m_model, &QAbstractItemModel::dataChanged, this, onChanged);
    connect(m_model, &QAbstractItemModel::layoutChanged, this, onChanged);
    connect(m_model, &QAbstractItemModel::modelReset, this, onChanged);

    // Asynchronously because other objects may still use the model being
    // destroyed, re-evaluating bindings immediately may lead to accessing it.
    connect(m_model, &QObject::destroyed, this,
            &ModelChangeTracker::onModelDestroyed, Qt::QueuedConnection);
}

void ModelChangeTracker::setRevision(int revision)
{
    if (m_revision == revision)
        return;

    m_revision = revision;
    emit revisionChanged();
}

void ModelChangeTracker::onModelContentChanged()
{
    if (m_enabled)
        setRevision(m_revision + 1);
}

void ModelChangeTracker::onModelDestroyed()
{
    // replaced in the meantime
    if (m_model)
        return;

    emit modelChanged();
    onModelContentChanged();
}

} // namespace qtmt
