#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QPointer>

namespace qtmt {

class ModelChangeTracker : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QAbstractItemModel* model READ model WRITE setModel
               RESET resetModel NOTIFY modelChanged)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)

public:
    explicit ModelChangeTracker(QObject* parent = nullptr);

    QAbstractItemModel* model() const;
    void setModel(QAbstractItemModel* model);
    void resetModel();

    bool enabled() const;
    void setEnabled(bool enabled);

    int revision() const;

    Q_INVOKABLE void reset();

signals:
    void modelChanged();
    void enabledChanged();
    void revisionChanged();

private slots:
    void onModelContentChanged();
    void onModelDestroyed();

private:
    void connectModel();
    void setRevision(int revision);

    QPointer<QAbstractItemModel> m_model;
    int m_revision = 0;
    bool m_enabled = true;
};

} // namespace qtmt
