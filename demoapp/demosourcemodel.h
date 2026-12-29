#pragma once

#include <QAbstractListModel>
#include <qqmlregistration.h>

// Simple model intended to be used as a source in demo pages. In contrast to
// ListModel it's able to emit all types of notifications: insertion, removal,
// move, data change, layout change and reset.
class DemoSourceModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    explicit DemoSourceModel(QObject* parent = nullptr);

    int count() const;

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void insertItems(int row, int count = 1);
    Q_INVOKABLE void removeItems(int row, int count = 1);

    // moves items to be placed starting from the given row, as in ListModel
    Q_INVOKABLE void moveItems(int from, int to, int count = 1);

    Q_INVOKABLE void edit(int row);

    // changes order, notified by layoutChanged. Optionally removes the last
    // item along with that change.
    Q_INVOKABLE void shuffle(bool removeLast = false);

    // replaces the whole content, notified by modelReset
    Q_INVOKABLE void reset(int count = 6);

signals:
    void countChanged();

private:
    enum Roles {
        NameRole = Qt::UserRole + 1, NumberRole, EvenRole
    };

    struct Item {
        int number = 0;
        int revision = 0;
    };

    Item createItem();

    QList<Item> m_items;
    int m_nextNumber = 1;
};
