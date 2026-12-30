#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QPointer>
#include <QVariant>

#include <utility>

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

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex& index, int role) const override;

signals:
    void leftModelChanged();
    void rightModelChanged();
    void joinRoleChanged();
    void rolesToJoinChanged();

private:
    void initializeIfReady(bool reset);
    void initialize(bool reset);

    void replaceSourceModel(QPointer<QAbstractItemModel>& target,
                            QAbstractItemModel* model,
                            void (LeftJoinModel::*changedSignal)());

    void trackChanges(QAbstractItemModel* previousModel,
                      QAbstractItemModel* model, bool& changing);
    void connectInitializationSignals();
    void connectLeftModelSignals();
    void connectRightModelSignals();
    void onRightModelReordered();
    void onRightModelLayoutChanged();
    void onSourceModelReset();
    bool hasLeftModelRoles() const;
    void onLeftModelDestroyed();
    void onRightModelDestroyed();

    // Value of the join role. Numbers are equal regardless of their type, other
    // values only to values of the same type.
    struct JoinKey {
        QVariant value;

        explicit JoinKey(QVariant value);

        bool operator==(const JoinKey& other) const;
        size_t hash(size_t seed) const;

        friend size_t qHash(const JoinKey& key, size_t seed)
        {
            return key.hash(seed);
        }
    };

    // lookup in the right model
    void addToRightIndex(int first, int last) const;
    void clearRightIndex();
    int findRightRow(const QVariant& value) const;
    QVariant rightKey(int row) const;
    QVariantList rightKeys(int first, int last) const;

    void emitAllRowsChanged(const QVector<int>& roles);
    void emitJoinedRowsChanged(const QVariantList& keys, const QVector<int>& roles);

    int m_rightModelRolesOffset = 0;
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

    // Maps key to the first row in the right model with that key. Built on first
    // use.
    mutable QHash<JoinKey, int> m_rightIndex;
    mutable bool m_rightIndexValid = false;

    // Number of rows in the right model known to have unique keys when the index
    // was dropped because of a change of the order, otherwise -1.
    int m_rightUniqueKeys = -1;

    // Set between e.g. rowsAboutToBeInserted and rowsInserted of a given model.
    // Rows of the right model can't be remembered then.
    bool m_leftModelChanging = false;
    bool m_rightModelChanging = false;
    bool m_overlapReported = false;
    QObject m_changesTracker;

    QVariantList m_removedKeys;

    // proxy's persistent indexes and corresponding left model's rows, kept
    // between layoutAboutToBeChanged and layoutChanged of the left model
    QList<std::pair<QModelIndex, QPersistentModelIndex>> m_layoutChangeIndexes;
};

} // namespace qtmt
