#pragma once

#include <QAbstractListModel>
#include <QPointer>

#include <vector>

namespace qtmt {

class MovableModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* sourceModel READ sourceModel
               WRITE setSourceModel NOTIFY sourceModelChanged)

    Q_PROPERTY(bool synced READ synced NOTIFY syncedChanged)
public:
    explicit MovableModel(QObject* parent = nullptr);

    void setSourceModel(QAbstractItemModel *sourceModel);
    QAbstractItemModel* sourceModel() const;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void desyncOrder();
    Q_INVOKABLE void syncOrder();
    Q_INVOKABLE void move(int from, int to, int count = 1);
    Q_INVOKABLE QVector<int> order() const;

    bool synced() const;

signals:
    void sourceModelChanged();
    void syncedChanged();

protected slots:
    void resetInternalData() override;

private:
    // source signals handling for synced state, only for top-level rows
    void syncedSourceRowsAboutToBeInserted(const QModelIndex& parent, int first,
                                           int last);
    void syncedSourceRowsInserted(const QModelIndex& parent);
    void syncedSourceRowsAboutToBeRemoved(const QModelIndex& parent, int first,
                                          int last);
    void syncedSourceRowsRemoved(const QModelIndex& parent);
    void syncedSourceRowsAboutToBeMoved(const QModelIndex& sourceParent,
                                        int sourceStart, int sourceEnd,
                                        const QModelIndex& destinationParent,
                                        int destinationRow);
    void syncedSourceRowsMoved(const QModelIndex& sourceParent, int sourceStart,
                               int sourceEnd,
                               const QModelIndex& destinationParent);
    void syncedSourceDataChanged(const QModelIndex& topLeft,
                           const QModelIndex& bottomRight,
                           const QVector<int>& roles);
    void sourceLayoutAboutToBeChanged(const QList<QPersistentModelIndex>& parents,
                                      QAbstractItemModel::LayoutChangeHint hint);
    void sourceLayoutChanged(const QList<QPersistentModelIndex>& parents,
                             QAbstractItemModel::LayoutChangeHint hint);

    // source signals handling for desynced state
    void desyncedSourceDataChanged(const QModelIndex& topLeft,
                                   const QModelIndex& bottomRight,
                                   const QVector<int>& roles);
    void sourceRowsInserted(const QModelIndex &parent, int first, int last);
    void sourceRowsAboutToBeRemoved(const QModelIndex &parent, int first, int last);
    void desyncedSourceLayoutChanged();
    void removeScatteredRows(const std::vector<int>& rows);

    // other
    bool isReorderingAllowed(const char* method) const;
    void connectSignals(bool synced);
    void syncOrderInternal();
    void desyncOrderInternal();

    QPointer<QAbstractItemModel> m_sourceModel;
    bool m_synced = true;
    std::vector<QPersistentModelIndex> m_indexes;

    // rows are being inserted, removed or moved, by the source or by move()
    bool m_rowsChanging = false;

    // helpers for handling layoutChanged from source when synced
    QList<QPersistentModelIndex> m_layoutChangePersistentIndexes;
    QModelIndexList m_proxyIndexes;
};

} // namespace qtmt
