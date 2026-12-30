#pragma once

#include <QAbstractItemModel>

#include <memory>

namespace qtmt {

// Tree with a single role "name", emitting granular signals, including moves
// between levels
class TreeModel : public QAbstractItemModel {

public:
    // names of the top-level rows
    explicit TreeModel(const QStringList& names);
    ~TreeModel() override;

    QModelIndex index(int row, int column,
                      const QModelIndex& parent = {}) const override;
    QModelIndex parent(const QModelIndex& index) const override;
    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex& index, int role) const override;

    void insert(const QString& name, int row, const QModelIndex& parent = {});
    void remove(int row, const QModelIndex& parent = {});
    void rename(const QString& name, const QModelIndex& index);

    // destination row as in beginMoveRows, returns false if the move is invalid
    bool move(int row, const QModelIndex& from, int destinationRow,
              const QModelIndex& to);

    // emits modelAboutToBeReset/modelReset, content remains the same
    void reset();

private:
    struct Node;

    Node* node(const QModelIndex& index) const;

    std::unique_ptr<Node> m_root;
};

} // namespace qtmt
