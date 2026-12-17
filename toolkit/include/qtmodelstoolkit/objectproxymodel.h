#pragma once

#include <QIdentityProxyModel>
#include <QMetaProperty>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlContext>

#include <memory>
#include <vector>

#include "modelsyncedcontainer.h"

class QQmlEngine;

namespace qtmt {

class RowChangeTracker;

class ObjectProxyModel : public QIdentityProxyModel
{
    Q_OBJECT

    Q_PROPERTY(QQmlComponent* delegate READ delegate
               WRITE setDelegate NOTIFY delegateChanged)

    Q_PROPERTY(QStringList expectedRoles READ expectedRoles
               WRITE setExpectedRoles NOTIFY expectedRolesChanged)

    Q_PROPERTY(QStringList exposedRoles READ exposedRoles
               WRITE setExposedRoles NOTIFY exposedRolesChanged)

public:
    explicit ObjectProxyModel(QObject* parent = nullptr);
    ~ObjectProxyModel() override;

    QVariant data(const QModelIndex& index, int role) const override;
    void setSourceModel(QAbstractItemModel* sourceModel) override;
    QHash<int, QByteArray> roleNames() const override;

    QQmlComponent* delegate() const;
    void setDelegate(QQmlComponent* delegate);

    void setExpectedRoles(const QStringList& expectedRoles);
    const QStringList& expectedRoles() const;

    void setExposedRoles(const QStringList& exposedRoles);
    const QStringList& exposedRoles() const;

    Q_INVOKABLE QObject* proxyObject(int index) const;

signals:
    void delegateChanged();
    void expectedRolesChanged();
    void exposedRolesChanged();

protected slots:
    void resetInternalData() override;

private slots:
    void emitQueuedDataChanged();

private:
    struct Entry {
        std::unique_ptr<QObject> proxy;
        QObject* rowData = nullptr;
        QQmlContext* context = nullptr;
        std::unique_ptr<RowChangeTracker> tracker;
    };

    friend class RowChangeTracker;

    // Property of delegate's instances being a source of an exposed role.
    struct ExposedProperty {
        QByteArray name;

        // Position of the property, usually the same in all instances. It's only
        // a hint, verified on every use.
        mutable int index = -1;
    };

    static QMetaProperty findProperty(const QObject* instance,
                                      const ExposedProperty& property);

    void queueDataChanged();

    QObject* createRowData(QQmlEngine* engine) const;

    bool isChangeAllowed(const char* property) const;
    void releaseRowObjects();
    void emitAllDataChanged();

    void initRoles();
    void updateRoleNames();
    void updateIndexes(int from, int to);

    QHash<int, QByteArray> findExpectedRoles(const QHash<int, QByteArray> &roleNames,
                                             const QStringList &expectedRoles);

    QPointer<QQmlComponent> m_delegate;
    QHash<int, QByteArray> m_expectedRoleNames;

    bool m_dataChangedQueued = false;

    QStringList m_expectedRoles;
    QStringList m_exposedRoles;
    std::vector<ExposedProperty> m_exposedProperties; // matches m_exposedRoles

    QHash<int, QByteArray> m_roleNames;
    QHash<int, int> m_exposedRolesMap; // role to index in m_exposedProperties

    // Type of the "model" object shared by all rows, created on first use.
    mutable std::unique_ptr<QQmlComponent> m_rowDataComponent;

    mutable ModelSyncedContainer<Entry> m_container;

    mutable bool m_creatingRowObject = false;
};

} // namespace qtmt
