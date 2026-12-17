#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QPointer>
#include <QVariant>

namespace qtmt {

class LeftJoinModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(QAbstractItemModel* leftModel READ leftModel
               WRITE setLeftModel NOTIFY leftModelChanged)

    Q_PROPERTY(QAbstractItemModel* rightModel READ rightModel
               WRITE setRightModel NOTIFY rightModelChanged)

    Q_PROPERTY(QString joinRole READ joinRole
               WRITE setJoinRole NOTIFY joinRoleChanged)

    Q_PROPERTY(QStringList rolesToJoin READ rolesToJoin
               WRITE setRolesToJoin NOTIFY rolesToJoinChanged)

    Q_PROPERTY(qsizetype cacheSize READ cacheSize WRITE setCacheSize NOTIFY cacheSizeChanged)

public:
    explicit LeftJoinModel(QObject* parent = nullptr);

    void setLeftModel(QAbstractItemModel* model);
    QAbstractItemModel* leftModel() const;

    void setRightModel(QAbstractItemModel* model);
    QAbstractItemModel* rightModel() const;

    void setJoinRole(const QString& joinRole);
    const QString& joinRole() const;

    void setRolesToJoin(const QStringList& roles);
    const QStringList& rolesToJoin() const;

    qsizetype cacheSize() const;
    void setCacheSize(qsizetype size);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex& index, int role) const override;

signals:
    void leftModelChanged();
    void rightModelChanged();
    void joinRoleChanged();
    void rolesToJoinChanged();
    void cacheSizeChanged();

private:
    void initializeIfReady(bool reset);
    void initialize(bool reset);

    void connectInitializationSignals();
    void connectLeftModelSignals();
    void connectRightModelSignals();

    // lookup in the right model
    void buildRightIndex() const;
    void clearRightIndex();
    int findRightRow(const QVariant& key) const;
    int matchRightRow(const QVariant& key) const;
    QVariantList rightKeys(int first, int last) const;

    void emitAllRowsChanged(const QVector<int>& roles);
    void emitJoinedRowsChanged(const QVariantList& keys, const QVector<int>& roles);

    int m_rightModelRolesOffset = 0;
    QHash<int, QByteArray> m_leftRoleNames;
    QHash<int, QByteArray> m_rightRoleNames;
    QHash<int, QByteArray> m_roleNames;
    mutable bool m_rolesFetched = false;
    QVector<int> m_joinedRoles;

    QString m_joinRole;
    QStringList m_rolesToJoin;
    int m_leftModelJoinRole = 0;
    int m_rightModelJoinRole = 0;

    QPointer<QAbstractItemModel> m_leftModel;
    QPointer<QAbstractItemModel> m_rightModel;

    bool m_initialized = false;

    qsizetype m_cacheSize = 1000; // not used, see cacheSize property

    // Maps key to the first row in the right model with that key. Built on first
    // use. Used only if all keys are of the same, indexable type.
    mutable QHash<QVariant, int> m_rightIndex;
    mutable int m_rightIndexType = QMetaType::UnknownType;
    mutable bool m_rightIndexValid = false;

    // Results of matching for keys which can't be looked up in the index
    mutable QHash<QVariant, int> m_matchedRows;

    // Set between rowsAboutToBe... and corresponding signal of the right model,
    // when rows can't be remembered
    bool m_rightModelChanging = false;
    QVariantList m_removedKeys;

    // helpers for handling layoutChanged from source
    QList<QPersistentModelIndex> m_layoutChangePersistentIndexes;
    QModelIndexList m_proxyIndexes;
};

} // namespace qtmt
