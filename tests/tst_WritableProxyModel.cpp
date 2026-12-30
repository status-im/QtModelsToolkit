#include <QAbstractItemModelTester>
#include <QAbstractListModel>
#include <QSignalSpy>
#include <QSortFilterProxyModel>
#include <QTest>
#include <QSortFilterProxyModel>
#include <memory>

#include <numeric>

#include <qtmodelstoolkit/snapshotmodel.h>
#include <qtmodelstoolkit/writableproxymodel.h>

#include <qtmodelstoolkit/testing/modelsignalsspy.h>
#include <qtmodelstoolkit/testing/modeltestutils.h>
#include <qtmodelstoolkit/testing/persistentindexestester.h>
#include <qtmodelstoolkit/testing/testmodel.h>
#include <qtmodelstoolkit/testing/treemodel.h>

using namespace qtmt;

namespace
{

class TestSourceModel : public QAbstractListModel
{

public:
    explicit TestSourceModel(QList<QPair<QString, QVariantList>> data,
                             int firstRole = 0)
        : m_data(std::move(data)), m_firstRole(firstRole)
    {
        m_roles.reserve(m_data.size());

        for (auto i = 0; i < m_data.size(); i++)
            m_roles.insert(m_firstRole + i, m_data.at(i).first.toUtf8());
    }

    int rowCount(const QModelIndex& parent) const override
    {
        if(parent.isValid()) return 0; //no children

        if(m_data.isEmpty()) return 0;

        return m_data.first().second.size();
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        role -= m_firstRole;

        if (!index.isValid() || role < 0 || role >= m_data.size())
            return {};

        const auto row = index.row();

        if (role >= m_data.length() || row >= m_data.at(0).second.length())
            return {};

        return m_data.at(role).second.at(row);
    }

    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override
    {
        if (!index.isValid() || role < 0 || role >= m_data.size())
            return false;

        const auto row = index.row();

        if (role >= m_data.length() || row >= m_data.at(0).second.length())
            return false;

        m_data[role].second[row] = value;
        emit dataChanged(index, index, { role });
        return true;
    }

    bool moveRows(const QModelIndex& sourceParent, int sourceRow, int count, const QModelIndex& destinationParent, int destinationChild) override
    {
        if (sourceParent.isValid() || destinationParent.isValid())
            return false;

        if (sourceRow < 0 || sourceRow + count > m_data.at(0).second.size())
            return false;

        if (destinationChild < 0 || destinationChild > m_data.at(0).second.size())
            return false;

        if (sourceRow == destinationChild)
            return true;

        if(!beginMoveRows(sourceParent, sourceRow, sourceRow + count - 1, destinationParent, destinationChild))
            return false;

        if (destinationChild > sourceRow) {
            destinationChild -= 1;
        }

        for (int i = 0; i < count; i++) {
            for (int j = 0; j < m_data.size(); j++) {
                auto& roleVariantList = m_data[j].second;
                roleVariantList.move(sourceRow + count - 1, destinationChild);
            }
        }

        endMoveRows();
        return true;
    }

    // sets values of many rows and roles, notifies with a single dataChanged
    void update(int first, const QMap<int, QVariantList>& values)
    {
        const auto count = values.first().size();

        for (auto it = values.begin(); it != values.end(); ++it)
            for (int i = 0; i < count; i++)
                m_data[it.key()].second[first + i] = it.value().at(i);

        emit dataChanged(index(first, 0), index(first + count - 1, 0),
                         values.keys());
    }

    void insert(int index, QVariantList row)
    {
        beginInsertRows(QModelIndex{}, index, index);

        assert(row.size() == m_data.size());

        for (int i = 0; i < m_data.size(); i++) {
            auto& roleVariantList = m_data[i].second;
            assert(index <= roleVariantList.size());
            roleVariantList.insert(index, row.at(i));
        }

        endInsertRows();
    }

    void insertTestRows(int index, const QList<QPair<QString, QVariantList>>& data)
    {
        if (data.isEmpty() || data.at(0).second.isEmpty())
            return;

        Q_ASSERT(data.size() == m_data.size());

        beginInsertRows(QModelIndex{}, index, index + data.at(0).second.size() - 1);

        for (int i = 0; i < data.size(); i++) {
            auto& roleVariantList = m_data[i].second;
            for (int j = 0; j < data.at(i).second.size(); j++)
                roleVariantList.insert(index + j, data.at(i).second.at(j));
        }

        endInsertRows();
    }

    void remove(int index, int count = 1)
    {
        beginRemoveRows(QModelIndex{}, index, index + count - 1);

        for (int i = 0; i < m_data.size(); i++) {
            auto& roleVariantList = m_data[i].second;
            assert(index < roleVariantList.size());
            roleVariantList.erase(roleVariantList.begin() + index, roleVariantList.begin() + index + count);
        }

        endRemoveRows();
    }

    QHash<int, QByteArray> roleNames() const override
    {
        return m_roles;
    }

    void reset(QList<QPair<QString, QVariantList>> data = {})
    {
        beginResetModel();
        m_data = std::move(data);
        endResetModel();
    }

private:
    QList<QPair<QString, QVariantList>> m_data;
    QHash<int, QByteArray> m_roles;
    int m_firstRole = 0;
};

} // anonymous namespace

class TestWritableProxyModel : public QObject
{
    Q_OBJECT
private slots:
    void initializationTest()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({});
        model.setSourceModel(&sourceModel);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.columnCount(), 1);
        QCOMPARE(model.dirty(), false);
    }

    void basicAccessTest()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.columnCount(), 1);
        QCOMPARE(model.dirty(), false);

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(0, 0), 1), "community_1");
        QCOMPARE(model.data(model.index(1, 0), 1), "community_2");
        QCOMPARE(model.data(model.index(0, 1), 0), {});
        QCOMPARE(model.data(model.index(1, 1), 0), {});
        QCOMPARE(model.data(model.index(0, 1), 1), {});
        QCOMPARE(model.data(model.index(1, 1), 1), {});
    }

    void basicSourceModelDataChange()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");

        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);

        sourceModel.setData(model.index(0, 0), "Token 1.1", 0);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(dataChangedSpy.count(), 1);

        QCOMPARE(dataChangedSpy.first().at(0), model.index(0, 0));
        QCOMPARE(dataChangedSpy.first().at(1), model.index(0, 0));
        QCOMPARE(dataChangedSpy.first().at(2).value<QVector<int>>(), { 0 });

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.1");
    }

    void basicSourceModelRemove()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy rowRemovedSpy(&model, &WritableProxyModel::rowsRemoved);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 2);

        sourceModel.remove(0);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.dirty(), false);
        QCOMPARE(rowRemovedSpy.count(), 1);
        QCOMPARE(rowRemovedSpy.first().at(1), 0);
        QCOMPARE(rowRemovedSpy.first().at(2), 0);
    }

    void basicSourceModelInsert()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy rowInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 2);

        sourceModel.insert(0, { "Token 0", "community_0" });
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.dirty(), false);
        QCOMPARE(rowInsertedSpy.count(), 1);
        QCOMPARE(rowInsertedSpy.first().at(1), 0);
        QCOMPARE(rowInsertedSpy.first().at(2), 0);
    }

    void basicSourceModelReset()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy modelResetSpy(&model, &WritableProxyModel::modelReset);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 2);

        sourceModel.reset();

        QCOMPARE(model.dirty(), false);
        QCOMPARE(modelResetSpy.count(), 1);
    }

    void basicProxyDataChange()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.data(model.index(0, 0), 0), QVariant("Token 1"));

        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);

        model.setData(model.index(0, 0), "Token 1.1", 0);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.1");
        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 1");
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(dataChangedSpy.first().at(0), model.index(0, 0));
        QCOMPARE(dataChangedSpy.first().at(1), model.index(0, 0));
        QCOMPARE(dataChangedSpy.first().at(2).value<QVector<int>>(), { 0 });

        model.setData(model.index(1, 0), "Token 2.1", 0);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 2.1");
        QCOMPARE(sourceModel.data(sourceModel.index(1, 0), 0), "Token 2");
        QCOMPARE(dataChangedSpy.count(), 2);
        QCOMPARE(dataChangedSpy.last().at(0), model.index(1, 0));
        QCOMPARE(dataChangedSpy.last().at(1), model.index(1, 0));
        QCOMPARE(dataChangedSpy.last().at(2).value<QVector<int>>(), { 0 });

        model.setData(model.index(0, 0), "community_1.1", 1);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.data(model.index(0, 0), 1), "community_1.1");
        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 1), "community_1");
        QCOMPARE(dataChangedSpy.count(), 3);
        QCOMPARE(dataChangedSpy.last().at(0), model.index(0, 0));
        QCOMPARE(dataChangedSpy.last().at(1), model.index(0, 0));
        QCOMPARE(dataChangedSpy.last().at(2).value<QVector<int>>(), { 1 });

        model.setData(model.index(1, 0), "community_2.1", 1);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.data(model.index(1, 0), 1), "community_2.1");
        QCOMPARE(sourceModel.data(sourceModel.index(1, 0), 1), "community_2");
        QCOMPARE(dataChangedSpy.count(), 4);
        QCOMPARE(dataChangedSpy.last().at(0), model.index(1, 0));
        QCOMPARE(dataChangedSpy.last().at(1), model.index(1, 0));
        QCOMPARE(dataChangedSpy.last().at(2).value<QVector<int>>(), { 1 });

        model.setItemData(model.index(0, 0), { { 0, "Token 1.2" }, { 1, "community_1.2" } });

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.2");
        QCOMPARE(model.data(model.index(0, 0), 1), "community_1.2");
        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 1");
        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 1), "community_1");
        QCOMPARE(dataChangedSpy.count(), 6);
        QCOMPARE(dataChangedSpy.last().at(0), model.index(0, 0));
        QCOMPARE(dataChangedSpy.last().at(1), model.index(0, 0));
        QCOMPARE(dataChangedSpy.last().at(2).value<QVector<int>>(), { 1 });
    }

    void basicProxyRemove()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2", "Token 3", "Token 4", "Toke 5"}},
           { "communityId", { "community_1", "community_2", "community_3", "community_4", "community_5" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy rowRemovedSpy(&model, &WritableProxyModel::rowsRemoved);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 5);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");
        model.removeRows(0, 2);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.dirty(), true);
        QCOMPARE(rowRemovedSpy.count(), 1);
        QCOMPARE(rowRemovedSpy.last().at(1), 0);
        QCOMPARE(rowRemovedSpy.last().at(2), 1);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 3");

        model.removeRows(0, 1);

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.dirty(), true);
        QCOMPARE(rowRemovedSpy.count(), 2);
        QCOMPARE(rowRemovedSpy.last().at(1), 0);
        QCOMPARE(rowRemovedSpy.last().at(2), 0);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 4");
    }

    void basicProxyInsert()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy rowInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");

        model.insertRows(0, 1);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.dirty(), true);
        QCOMPARE(rowInsertedSpy.count(), 1);
        QCOMPARE(rowInsertedSpy.first().at(1), 0);
        QCOMPARE(rowInsertedSpy.first().at(2), 0);
        QCOMPARE(model.data(model.index(0, 0), 0), {});

        model.setData(model.index(0, 0), "Token 0", 0);

        QCOMPARE(model.data(model.index(-1, 0), 1), {});
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(0, 0), 1), {});
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(1, 0), 1), "community_1");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(2, 0), 1), "community_2");
        QCOMPARE(model.data(model.index(3, 0), 0), {});

        model.setData(model.index(0, 0), "community_0", 1);

        QCOMPARE(model.data(model.index(-1, 0), 1), {});
        QCOMPARE(model.data(model.index(0, 0), 1), "community_0");
        QCOMPARE(model.data(model.index(1, 0), 1), "community_1");
        QCOMPARE(model.data(model.index(2, 0), 1), "community_2");
        QCOMPARE(model.data(model.index(3, 0), 1), {});

        model.insert(0, {{ "title", "Token -1"}, {"communityId", "community_-1" }});

        QCOMPARE(model.rowCount(), 4);
        QCOMPARE(model.data(model.index(-1, 0), 1), {});
        QCOMPARE(model.data(model.index(0, 0), 0), "Token -1");
        QCOMPARE(model.data(model.index(0, 0), 1), "community_-1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(1, 0), 1), "community_0");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(2, 0), 1), "community_1");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(3, 0), 1), "community_2");
        QCOMPARE(model.data(model.index(4, 0), 0), {});

        QCOMPARE(model.dirty(), true);
        QCOMPARE(rowInsertedSpy.count(), 2);
        QCOMPARE(rowInsertedSpy.last().at(1), 0);
        QCOMPARE(rowInsertedSpy.last().at(2), 0);

        model.insert(4, {{ "title", "Token -4"}, {"communityId", "community_-4" }});

        QCOMPARE(model.rowCount(), 5);
        QCOMPARE(model.data(model.index(-1, 0), 1), {});
        QCOMPARE(model.data(model.index(0, 0), 0), "Token -1");
        QCOMPARE(model.data(model.index(0, 0), 1), "community_-1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(1, 0), 1), "community_0");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(2, 0), 1), "community_1");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(3, 0), 1), "community_2");
        QCOMPARE(model.data(model.index(4, 0), 0), "Token -4");
        QCOMPARE(model.data(model.index(4, 0), 1), "community_-4");

        QCOMPARE(model.dirty(), true);
        QCOMPARE(rowInsertedSpy.count(), 3);
        QCOMPARE(rowInsertedSpy.last().at(1), 4);
        QCOMPARE(rowInsertedSpy.last().at(2), 4);

        model.insert(6, {{ "title", "Token -5"}, {"communityId", "community_-5" }});

        QCOMPARE(model.rowCount(), 5);
        QCOMPARE(model.dirty(), true);
        QCOMPARE(rowInsertedSpy.count(), 3);
    }

    void updatedDataChangesInSourceModel()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);

        sourceModel.setData(sourceModel.index(0, 0), "Token 1.1", 0);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.1");
        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 1.1");
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(dataChangedSpy.first().at(0), model.index(0, 0));
        QCOMPARE(dataChangedSpy.first().at(1), model.index(0, 0));

        model.setData(model.index(0, 0), "Token 1.2", 0);

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.2");
        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 1.1");
        QCOMPARE(dataChangedSpy.count(), 2);

        sourceModel.setData(sourceModel.index(0, 0), "Token 1.3", 0);

        //updated role does not change on source model change
        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.2");
        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 1.3");
        QCOMPARE(dataChangedSpy.count(), 2);

        sourceModel.setData(sourceModel.index(0, 0), "community_1.1", 1);

        //other roles can change
        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.data(model.index(0, 0), 1), "community_1.1");
        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 1), "community_1.1");
        QCOMPARE(dataChangedSpy.count(), 3);

        // source model matches proxy model
        sourceModel.setData(sourceModel.index(0, 0), "Token 1.2", 0);
        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.2");
        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 1.2");
        QCOMPARE(dataChangedSpy.count(), 3);
    }

    void removedDataChangesInSourceModel()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsRemovedSpy(&model, &WritableProxyModel::rowsRemoved);

        model.removeRows(0, 1);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(rowsRemovedSpy.count(), 1);

        sourceModel.setData(sourceModel.index(0, 0), "Token 1.2", 0);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 2");
        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(rowsRemovedSpy.count(), 1);

        // source model matches proxy
        sourceModel.remove(0);
        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 2");
        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(rowsRemovedSpy.count(), 1);
    }

    void updatedDataIsKeptAfterSourceModelRemove()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        model.setData(model.index(0, 0), "Token 1.1", 0);

        QSignalSpy rowsRemovedSpy(&model, &WritableProxyModel::rowsRemoved);
        QSignalSpy modelResetSpy(&model, &WritableProxyModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        sourceModel.remove(0);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(0, 0), 1), "community_1");
        QCOMPARE(model.data(model.index(1, 0), 1), "community_2");

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(rowsInsertedSpy.count(), 0);
    }

    void allRolesAreKeptAfterSourceModelRemove_data()
    {
        QTest::addColumn<int>("firstRole");
        QTest::addColumn<bool>("reset");

        // roles used by most of models, not covered by default itemData()
        const int userRole = Qt::UserRole + 1;

        QTest::newRow("removal, roles from 0") << 0 << false;
        QTest::newRow("removal, user roles") << userRole << false;
        QTest::newRow("reset, roles from 0") << 0 << true;
        QTest::newRow("reset, user roles") << userRole << true;
    }

    void allRolesAreKeptAfterSourceModelRemove()
    {
        QFETCH(int, firstRole);
        QFETCH(bool, reset);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }},
           { "color", { "red", "green" }}
        }, firstRole);

        WritableProxyModel model;
        model.setSourceModel(&sourceModel);

        QVERIFY(model.set(1, {{ "title", "Token 2.1" }}));

        if (reset)
            sourceModel.reset();
        else
            sourceModel.remove(0, 2);

        const QVariantMap expected {
            { "title", "Token 2.1" },
            { "communityId", "community_2" },
            { "color", "green" }
        };

        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.get(0), expected);
        QCOMPARE(model.getInsertedItems(), QVariantList{ expected });
    }

    void updatedAndRemovedRowIsNotRestored_data()
    {
        QTest::addColumn<bool>("reset");

        QTest::newRow("removal") << false;
        QTest::newRow("reset") << true;
    }

    void updatedAndRemovedRowIsNotRestored()
    {
        QFETCH(bool, reset);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2", "Token 3" }},
           { "communityId", { "community_1", "community_2", "community_3" }}
        });

        WritableProxyModel model;
        model.setSourceModel(&sourceModel);

        // row edited and then removed in the proxy
        QVERIFY(model.setData(model.index(1, 0), "Token 2.1", 0));
        QVERIFY(model.remove(1));
        QCOMPARE(model.rowCount(), 2);

        if (reset) {
            sourceModel.reset();
            QCOMPARE(model.rowCount(), 0);
        } else {
            sourceModel.remove(1);
            QCOMPARE(model.rowCount(), 2);
            QCOMPARE(model.index(0, 0).data(0), "Token 1");
            QCOMPARE(model.index(1, 0).data(0), "Token 3");
        }

        QCOMPARE(model.getInsertedItems(), QVariantList{});
        QCOMPARE(model.dirty(), false);
    }

    void modifiedRowsAreKeptAfterSourceModelReset_data()
    {
        QTest::addColumn<int>("count");
        QTest::addColumn<QList<int>>("inserted");
        QTest::addColumn<QList<int>>("edited");

        QTest::newRow("first two") << 4 << QList<int>{} << QList<int>{ 0, 1 };
        QTest::newRow("first and last") << 4 << QList<int>{} << QList<int>{ 0, 3 };
        QTest::newRow("scattered") << 4 << QList<int>{} << QList<int>{ 1, 3 };
        QTest::newRow("all") << 4 << QList<int>{} << QList<int>{ 0, 1, 2, 3 };
        QTest::newRow("inserted") << 4 << QList<int>{ 0, 3, 6 } << QList<int>{};
        QTest::newRow("inserted and edited")
                << 4 << QList<int>{ 0, 3 } << QList<int>{ 1, 5 };

        QList<int> manyRows(100);
        std::iota(manyRows.begin(), manyRows.end(), 0);
        QTest::newRow("many") << 100 << QList<int>{} << manyRows;
    }

    void modifiedRowsAreKeptAfterSourceModelReset()
    {
        QFETCH(int, count);
        QFETCH(QList<int>, inserted);
        QFETCH(QList<int>, edited);

        QVariantList titles;

        for (int i = 0; i < count; i++)
            titles << QString("Token %1").arg(i);

        for (bool toEmpty : { true, false }) {
            TestSourceModel sourceModel({{ "title", titles }, { "id", titles }});

            WritableProxyModel model;
            QAbstractItemModelTester tester(&model);
            model.setSourceModel(&sourceModel);

            for (int row : inserted)
                QVERIFY(model.insert(row, {{ "title", "New" },
                                           { "id", QString("New %1").arg(row) }}));

            for (int row : edited)
                QVERIFY(model.setData(model.index(row, 0), "Edited", 0));

            // modified rows are moved to the beginning, in the same order
            QStringList expected;

            for (int i = 0; i < model.rowCount(); i++) {
                const auto title = model.index(i, 0).data(0).toString();

                if (title == "New" || title == "Edited")
                    expected << model.index(i, 0).data(1).toString();
            }

            QCOMPARE(expected.size(), inserted.size() + edited.size());

            QVariantList newTitles;

            if (!toEmpty)
                newTitles << "Other 1" << "Other 2";

            sourceModel.reset({{ "title", newTitles }, { "id", newTitles }});

            for (const auto& title : std::as_const(newTitles))
                expected << title.toString();

            QStringList ids;

            for (int i = 0; i < model.rowCount(); i++)
                ids << model.index(i, 0).data(1).toString();

            QCOMPARE(ids, expected);
            QCOMPARE(model.getInsertedItems().size(),
                     inserted.size() + edited.size());
            QCOMPARE(model.dirty(), true);
        }
    }

    void rolesOfSourceModelChange()
    {
        TestModel sourceModel;
        TestModel otherModel({{ "a", { "a1" }}, { "b", { "b1" }}});

        WritableProxyModel model;
        model.setSourceModel(&otherModel);
        QCOMPARE(model.index(0, 0).data(1), "b1");

        // different source model
        model.setSourceModel(&sourceModel);
        QCOMPARE(model.rowCount(), 0);

        // roles appear with the first insertion
        sourceModel.appendAndInitRoles({{ "a", { "a1", "a2" }}});
        QCOMPARE(model.index(1, 0).data(0), "a2");
        QCOMPARE(model.index(1, 0).data(1), QVariant());

        // roles are changed on reset
        sourceModel.reset({{ "a", { "a3" }}, { "b", { "b3" }}});
        QCOMPARE(model.index(0, 0).data(0), "a3");
        QCOMPARE(model.index(0, 0).data(1), "b3");

        // role unknown to the source is not exposed, even if set
        QVERIFY(model.setData(model.index(0, 0), "x", 5));
        QCOMPARE(model.index(0, 0).data(5), QVariant());

        // role removed on reset is not exposed, also for rows kept in the proxy
        QVERIFY(model.setData(model.index(0, 0), "b3_", 1));
        QCOMPARE(model.index(0, 0).data(1), "b3_");

        sourceModel.reset({{ "a", { "a4" }}});
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.index(0, 0).data(0), "a3");
        QCOMPARE(model.index(0, 0).data(1), QVariant());
        QCOMPARE(model.index(1, 0).data(0), "a4");
    }

    void updatedDataIsKeptAfterSourceModelResetToEmpty()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        model.setData(model.index(0, 0), "Token 1.1", 0);

        QSignalSpy rowsRemovedSpy(&model, &WritableProxyModel::rowsRemoved);
        QSignalSpy modelResetSpy(&model, &WritableProxyModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        sourceModel.reset();

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.1");
        QCOMPARE(model.data(model.index(1, 0), 0), {});
        QCOMPARE(model.data(model.index(0, 0), 1), "community_1");
        QCOMPARE(model.data(model.index(1, 0), 1), {});

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(rowsInsertedSpy.count(), 0);
    }

    void updatedDataIsKeptAfterSourceModelResetToNew()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy rowsRemovedSpy(&model, &WritableProxyModel::rowsRemoved);
        QSignalSpy modelResetSpy(&model, &WritableProxyModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        model.setData(model.index(1, 0), "Token 2.1", 0);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 2.1");
        QCOMPARE(model.data(model.index(0, 0), 1), "community_1");
        QCOMPARE(model.data(model.index(1, 0), 1), "community_2");

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(rowsInsertedSpy.count(), 0);

        sourceModel.reset({
           { "title", { "Token 3", "Token 4" }},
           { "communityId", { "community_3", "community_4" }}
        });

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 3);

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(rowsInsertedSpy.count(), 0);

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 2.1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 4");
        QCOMPARE(model.data(model.index(3, 0), 1), {});

        QCOMPARE(model.data(model.index(0, 0), 1), "community_2");
        QCOMPARE(model.data(model.index(1, 0), 1), "community_3");
        QCOMPARE(model.data(model.index(2, 0), 1), "community_4");
        QCOMPARE(model.data(model.index(3, 0), 1), {});

        sourceModel.reset({});

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 1);

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 2.1");
        QCOMPARE(model.data(model.index(0, 0), 1), "community_2");

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 2);
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(rowsInsertedSpy.count(), 0);


        sourceModel.reset({
           { "id", { "community_5", "community_6" }},
           { "name", { "Token 5", "Token 6" }}
        });

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 3);

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 2.1");
        QCOMPARE(model.data(model.index(1, 0), 0), "community_5");
        QCOMPARE(model.data(model.index(2, 0), 0), "community_6");
        QCOMPARE(model.data(model.index(3, 0), 1), {});
    }

    void updaedDataIsNotKeptAfterSourceRemove()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2", "Token3" }},
           { "communityId", { "community_1", "community_2", "community_3" }}});

        model.setSourceModel(&sourceModel);
        model.setProperty("syncedRemovals", true);

        QSignalSpy rowsRemovedSpy(&model, &WritableProxyModel::rowsRemoved);
        QSignalSpy modelResetSpy(&model, &WritableProxyModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.syncedRemovals(), true);

        model.setData(model.index(0, 0), "Token 1.1", 0);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 3);

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.1");
        QCOMPARE(dataChangedSpy.count(), 1);

        sourceModel.remove(0);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 2");

        QCOMPARE(rowsRemovedSpy.count(), 1);
        QCOMPARE(rowsRemovedSpy.first().at(1), 0);
        QCOMPARE(rowsRemovedSpy.first().at(2), 0);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(rowsInsertedSpy.count(), 0);

        model.setData(model.index(0, 0), "Token 2.1", 0);

        QCOMPARE(model.dirty(), true);

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 2.1");

        sourceModel.reset({
           { "title", { "Token 3", "Token 4" }},
           { "communityId", { "community_3", "community_4" }}
        });

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(rowsRemovedSpy.count(), 1);
        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 2);
        QCOMPARE(rowsInsertedSpy.count(), 0);
    }

    void dataIsAccessibleAfterSourceModelMove()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        // register types to avoid warnings regarding signal params
        qRegisterMetaType<QList<QPersistentModelIndex>>();
        qRegisterMetaType<QAbstractItemModel::LayoutChangeHint>();

        QSignalSpy rowsRemovedSpy(&model, &WritableProxyModel::rowsRemoved);
        QSignalSpy modelResetSpy(&model, &WritableProxyModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        QSignalSpy layoutChangedSpy(&model, &WritableProxyModel::layoutChanged);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });
        model.setSourceModel(&sourceModel);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(rowsInsertedSpy.count(), 0);
        QCOMPARE(layoutChangedSpy.count(), 0);

        model.setData(model.index(0, 0), "Token 1.1", 0);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(rowsInsertedSpy.count(), 0);
        QCOMPARE(layoutChangedSpy.count(), 0);

        PersistentIndexesTester indexesTester(&model);

        {
            SnapshotModel snapshot(model);

            QObject context;
            connect(&model, &WritableProxyModel::layoutAboutToBeChanged, &context,
                    [&snapshot, &model] {
                QVERIFY(isSame(snapshot, model));
            });

            sourceModel.moveRows({}, 1, 1, {}, 0);
        }

        QVERIFY(indexesTester.compare());

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 2");
        QCOMPARE(sourceModel.data(sourceModel.index(1, 0), 0), "Token 1");

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 1.1");

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(rowsInsertedSpy.count(), 0);
        QCOMPARE(layoutChangedSpy.count(), 1);
    }

    void dataIsAccessibleAfterSourceModelMove2()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2", "Token 3", "Token 4" }},
           { "communityId", { "community_1", "community_2", "community_3", "community_4" }}
        });
        model.setSourceModel(&sourceModel);

        model.setData(model.index(0, 0), "Token 1.1", 0);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1.1");

        model.insert(2);
        model.setData(model.index(2, 0), "Token 5.1", 0);
        model.setData(model.index(2, 0), "community_5.1", 1);

        PersistentIndexesTester indexesTester(&model);
        bool success = sourceModel.moveRows({}, 1, 2, {}, 0);

        QVERIFY(success);
        QVERIFY(indexesTester.compare());

        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 2");
        QCOMPARE(sourceModel.data(sourceModel.index(1, 0), 0), "Token 3");
        QCOMPARE(sourceModel.data(sourceModel.index(2, 0), 0), "Token 1");
        QCOMPARE(sourceModel.data(sourceModel.index(3, 0), 0), "Token 4");

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 5.1");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 1.1");
        QCOMPARE(model.data(model.index(4, 0), 0), "Token 4");


        QCOMPARE(model.rowCount(), 5);
        QCOMPARE(model.dirty(), true);
    }

    void proxyRemovedButSourceModelIsMovingRow()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2", "Token 3" }},
           { "communityId", { "community_1", "community_2", "community_3" }}
        });
        model.setSourceModel(&sourceModel);

        model.removeRows(2, 1);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(2, 0), 0), {});
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");

        PersistentIndexesTester indexesTester(&model);
        PersistentIndexesTester sourceIndexesTester(&sourceModel);

        QVERIFY(sourceModel.moveRows({}, 2, 1, {}, 0));
        QVERIFY(sourceIndexesTester.compare());
        QVERIFY(indexesTester.compare());
        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 3");
        QCOMPARE(sourceModel.data(sourceModel.index(1, 0), 0), "Token 1");
        QCOMPARE(sourceModel.data(sourceModel.index(2, 0), 0), "Token 2");

        QCOMPARE(model.data(model.index(2, 0), 0), {});
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");

        QVERIFY(sourceModel.moveRows({}, 1, 1, {}, 0));
        QVERIFY(sourceIndexesTester.compare());
        QVERIFY(indexesTester.compare());
        QCOMPARE(model.rowCount(), 2);

        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 1");
        QCOMPARE(sourceModel.data(sourceModel.index(1, 0), 0), "Token 3");
        QCOMPARE(sourceModel.data(sourceModel.index(2, 0), 0), "Token 2");

        QCOMPARE(model.data(model.index(2, 0), 0), {});
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");

        indexesTester.storeIndexesAndData();
        sourceIndexesTester.storeIndexesAndData();
        QVERIFY(sourceModel.moveRows({}, 0, 1, {}, 3));
        QVERIFY(sourceIndexesTester.compare());
        QVERIFY(indexesTester.compare());
        QCOMPARE(model.rowCount(), 2);

       QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 3");
       QCOMPARE(sourceModel.data(sourceModel.index(1, 0), 0), "Token 2");
       QCOMPARE(sourceModel.data(sourceModel.index(2, 0), 0), "Token 1");

       QCOMPARE(model.data(model.index(2, 0), 0), {});
       QCOMPARE(model.data(model.index(1, 0), 0), "Token 1");
       QCOMPARE(model.data(model.index(0, 0), 0), "Token 2");
    }

    void proxyInsertedButSourceMovesRows()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2", "Token 3" }},
           { "communityId", { "community_1", "community_2", "community_3" }}
        });
        model.setSourceModel(&sourceModel);

        model.insertRows(0, 1);
        model.setData(model.index(0, 0), "Token 0", 0);
        model.setData(model.index(0, 0), "community_0", 1);

        model.insertRows(4, 1);
        model.setData(model.index(4, 0), "Token 4", 0);
        model.setData(model.index(4, 0), "community_4", 1);

        model.removeRows(1, 1);

        /*
            Token 0
            Token 1 -> removed
            Token 2
            Token 3
            Token 4
        */

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 0");
        //QCOMPARE(model.data(model.index(1, 0), 0), QVariant("Token 1")); -> removed
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 4");

        sourceModel.moveRows({}, 2, 1, {}, 0);

        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 3");
        QCOMPARE(sourceModel.data(sourceModel.index(1, 0), 0), "Token 1");
        QCOMPARE(sourceModel.data(sourceModel.index(2, 0), 0), "Token 2");

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 4");

        sourceModel.moveRows({}, 1, 1, {}, 0);

        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 1");
        QCOMPARE(sourceModel.data(sourceModel.index(1, 0), 0), "Token 3");
        QCOMPARE(sourceModel.data(sourceModel.index(2, 0), 0), "Token 2");

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 4");

        sourceModel.moveRows({}, 2, 1, {}, 0);

        QCOMPARE(sourceModel.data(sourceModel.index(0, 0), 0), "Token 2");
        QCOMPARE(sourceModel.data(sourceModel.index(1, 0), 0), "Token 1");
        QCOMPARE(sourceModel.data(sourceModel.index(2, 0), 0), "Token 3");

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 4");
        QCOMPARE(model.data(model.index(4, 0), 0), {});

        auto map = model.toVariantMap();

        QCOMPARE(model.data(model.index(0, 0), 0), map.value("0").value<QVariantMap>().value("0"));
        QCOMPARE(model.data(model.index(1, 0), 0), map.value("1").value<QVariantMap>().value("0"));
        QCOMPARE(model.data(model.index(2, 0), 0), map.value("2").value<QVariantMap>().value("0"));
        QCOMPARE(model.data(model.index(3, 0), 0), map.value("3").value<QVariantMap>().value("0"));

        QCOMPARE(model.data(model.index(0, 0), 1), map.value("0").value<QVariantMap>().value("1"));
        QCOMPARE(model.data(model.index(1, 0), 1), map.value("1").value<QVariantMap>().value("1"));
        QCOMPARE(model.data(model.index(2, 0), 1), map.value("2").value<QVariantMap>().value("1"));
        QCOMPARE(model.data(model.index(3, 0), 1), map.value("3").value<QVariantMap>().value("1"));

        model.revert();

        QCOMPARE(model.data(model.index(0, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(3, 0), 0), {});
    }

    void proxyAndSourceInserts()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "title", { "Token 1", "Token 2", "Token 3", "Token 4"}},
           { "communityId", { "community_1", "community_2", "community_3", "community_4"}}
        });
        model.setSourceModel(&sourceModel);

        model.insertRows(4, 1);
        model.setData(model.index(4, 0), "Token inserted 1", 0);
        model.setData(model.index(4, 0), "community_inserted_1", 1);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 5);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 4");
        QCOMPARE(model.data(model.index(4, 0), 0), "Token inserted 1");

        sourceModel.insert(1, {"Token 0", "community_0"});

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 6);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(4, 0), 0), "Token 4");
        QCOMPARE(model.data(model.index(5, 0), 0), "Token inserted 1");

        model.insertRows(6, 1);
        model.setData(model.index(6, 0), "Token inserted 2", 0);
        model.setData(model.index(6, 0), "community_inserted_2", 1);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 7);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(4, 0), 0), "Token 4");
        QCOMPARE(model.data(model.index(5, 0), 0), "Token inserted 1");
        QCOMPARE(model.data(model.index(6, 0), 0), "Token inserted 2");

        // Insert out of bounds
        model.insertRows(8, 1);
        model.setData(model.index(8, 0), "Token inserted 3", 0);
        model.setData(model.index(8, 0), "community_inserted_3", 1);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 7);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(4, 0), 0), "Token 4");
        QCOMPARE(model.data(model.index(5, 0), 0), "Token inserted 1");
        QCOMPARE(model.data(model.index(6, 0), 0), "Token inserted 2");

        model.insertRows(-1, 1);
        model.setData(model.index(-1, 0), "Token inserted 4", 0);
        model.setData(model.index(-1, 0), "community_inserted_4", 1);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 7);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(4, 0), 0), "Token 4");
        QCOMPARE(model.data(model.index(5, 0), 0), "Token inserted 1");
        QCOMPARE(model.data(model.index(6, 0), 0), "Token inserted 2");

        // source model matches proxy model
        sourceModel.insertTestRows(5, {
           { "title", { "Token inserted 1", "Token inserted 2"}},
           { "communityId", { "community_inserted_1", "community_inserted_2"}}
        });

        QCOMPARE(sourceModel.data(sourceModel.index(4, 0), 0), "Token 4");
        QCOMPARE(sourceModel.data(sourceModel.index(5, 0), 0), "Token inserted 1");
        QCOMPARE(sourceModel.data(sourceModel.index(5, 0), 1), "community_inserted_1");
        QCOMPARE(sourceModel.data(sourceModel.index(6, 0), 0), "Token inserted 2");
        QCOMPARE(sourceModel.data(sourceModel.index(6, 0), 1), "community_inserted_2");

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 7);

        sourceModel.insertTestRows(2, {
           { "title", { "Token 0.1", "Token 0.2"}},
           { "communityId", { "community_0.1", "community_0.2"}}
        });

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 9);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(1, 0), 0), "Token 0");
        QCOMPARE(model.data(model.index(2, 0), 0), "Token 0.1");
        QCOMPARE(model.data(model.index(2, 0), 1), "community_0.1");
        QCOMPARE(model.data(model.index(3, 0), 0), "Token 0.2");
        QCOMPARE(model.data(model.index(3, 0), 1), "community_0.2");
        QCOMPARE(model.data(model.index(4, 0), 0), "Token 2");
        QCOMPARE(model.data(model.index(5, 0), 0), "Token 3");
        QCOMPARE(model.data(model.index(6, 0), 0), "Token 4");
        QCOMPARE(model.data(model.index(7, 0), 0), "Token inserted 1");
        QCOMPARE(model.data(model.index(8, 0), 0), "Token inserted 2");
    }

    void sourceModelRemovesAll()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "id", { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"}},
           { "title", { "Token 1", "Token 2", "Token 3", "Token 4", "Token 5", "Token 6", "Token 7", "Token 8", "Token 9", "Token 10" }},
           { "communityId", { "community_1", "community_2", "community_3", "community_4", "community_5", "community_6", "community_7", "community_8", "community_9", "community_10" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy rowsRemovedSpy(&model, &WritableProxyModel::rowsRemoved);
        QSignalSpy modelResetSpy(&model, &WritableProxyModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        sourceModel.remove(0, 10);

        QCOMPARE(sourceModel.rowCount({}), 0);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 0);

        QCOMPARE(rowsRemovedSpy.count(), 1);
        QCOMPARE(rowsRemovedSpy.first().at(1), 0);
        QCOMPARE(rowsRemovedSpy.first().at(2), 9);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(rowsInsertedSpy.count(), 0);
    }

    void proxyInsertButSourceRemovesAll()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "id", { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"}},
           { "title", { "Token 1", "Token 2", "Token 3", "Token 4", "Token 5", "Token 6", "Token 7", "Token 8", "Token 9", "Token 10" }},
           { "communityId", { "community_1", "community_2", "community_3", "community_4", "community_5", "community_6", "community_7", "community_8", "community_9", "community_10" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy rowsRemovedSpy(&model, &WritableProxyModel::rowsRemoved);
        QSignalSpy modelResetSpy(&model, &WritableProxyModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        model.insertRows(10, 1);
        model.setData(model.index(10, 0), "0", 0);
        model.setData(model.index(10, 0), "Token 0", 1);
        model.setData(model.index(10, 0), "community_0", 2);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 11);

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 3);
        QCOMPARE(rowsInsertedSpy.count(), 1);


        sourceModel.remove(0, 10);
        QCOMPARE(model.data(model.index(0, 0), 0), "0");
        QCOMPARE(model.data(model.index(0, 0), 1), "Token 0");
        QCOMPARE(model.data(model.index(0, 0), 2), "community_0");

        QCOMPARE(sourceModel.rowCount({}), 0);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 1);

        QCOMPARE(rowsRemovedSpy.count(), 1);
        QCOMPARE(rowsRemovedSpy.first().at(1), 0);
        QCOMPARE(rowsRemovedSpy.first().at(2), 9);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 3);
        QCOMPARE(rowsInsertedSpy.count(), 1);

        model.revert();

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 0);

        QCOMPARE(rowsRemovedSpy.count(), 1);
        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 3);
        QCOMPARE(rowsInsertedSpy.count(), 1);
    }

    void proxyUpdateButSourceRemovesAll()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "id", { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"}},
           { "title", { "Token 1", "Token 2", "Token 3", "Token 4", "Token 5", "Token 6", "Token 7", "Token 8", "Token 9", "Token 10" }},
           { "communityId", { "community_1", "community_2", "community_3", "community_4", "community_5", "community_6", "community_7", "community_8", "community_9", "community_10" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy rowsRemovedSpy(&model, &WritableProxyModel::rowsRemoved);
        QSignalSpy modelResetSpy(&model, &WritableProxyModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 10);

        model.setData(model.index(9, 0), "0", 0);
        model.setData(model.index(9, 0), "Token 0", 1);
        model.setData(model.index(9, 0), "community_0", 2);

        QCOMPARE(model.data(model.index(9, 0), 0), "0");
        QCOMPARE(model.data(model.index(9, 0), 1), "Token 0");
        QCOMPARE(model.data(model.index(9, 0), 2), "community_0");
        QCOMPARE(model.data(model.index(8, 0), 0), "9");
        QCOMPARE(model.data(model.index(8, 0), 1), "Token 9");
        QCOMPARE(model.data(model.index(8, 0), 2), "community_9");

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 10);

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 3);
        QCOMPARE(rowsInsertedSpy.count(), 0);

        sourceModel.remove(0, 10);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(sourceModel.rowCount({}), 0);


        QCOMPARE(model.data(model.index(0, 0), 0), "0");
        QCOMPARE(model.data(model.index(0, 0), 1), "Token 0");
        QCOMPARE(model.data(model.index(0, 0), 2), "community_0");

        QCOMPARE(rowsRemovedSpy.count(), 1);
        QCOMPARE(rowsRemovedSpy.first().at(1), 0);
        QCOMPARE(rowsRemovedSpy.first().at(2), 8);
    }

    void proxyRemoveButSourceRemovesAll()
    {
        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);

        TestSourceModel sourceModel({
           { "id", { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"}},
           { "title", { "Token 1", "Token 2", "Token 3", "Token 4", "Token 5", "Token 6", "Token 7", "Token 8", "Token 9", "Token 10" }},
           { "communityId", { "community_1", "community_2", "community_3", "community_4", "community_5", "community_6", "community_7", "community_8", "community_9", "community_10" }}
        });
        model.setSourceModel(&sourceModel);

        QSignalSpy rowsRemovedSpy(&model, &WritableProxyModel::rowsRemoved);
        QSignalSpy modelResetSpy(&model, &WritableProxyModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsInsertedSpy(&model, &WritableProxyModel::rowsInserted);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 10);

        //remove last
        model.removeRows(9, 1);

        QCOMPARE(model.dirty(), true);
        QCOMPARE(model.rowCount(), 9);

        QCOMPARE(rowsRemovedSpy.count(), 1);
        QCOMPARE(rowsRemovedSpy.first().at(1), 9);
        QCOMPARE(rowsRemovedSpy.first().at(2), 9);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(rowsInsertedSpy.count(), 0);

        sourceModel.remove(0, 10);

        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 0);

        QCOMPARE(rowsRemovedSpy.count(), 2);
        QCOMPARE(rowsRemovedSpy.last().at(1), 0);
        QCOMPARE(rowsRemovedSpy.last().at(2), 8);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(rowsInsertedSpy.count(), 0);
    }

    void proxyOperationsAfterSourceDelete()
    {
        WritableProxyModel *model = new WritableProxyModel;
        QAbstractItemModelTester tester(model);

        TestSourceModel* sourceModel = new TestSourceModel({
           { "id", { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"}},
           { "title", { "Token 1", "Token 2", "Token 3", "Token 4", "Token 5", "Token 6", "Token 7", "Token 8", "Token 9", "Token 10" }},
           { "communityId", { "community_1", "community_2", "community_3", "community_4", "community_5", "community_6", "community_7", "community_8", "community_9", "community_10" }}
        });

        model->setSourceModel(sourceModel);

        QSignalSpy rowsRemovedSpy(model, &WritableProxyModel::rowsRemoved);
        QSignalSpy modelResetSpy(model, &WritableProxyModel::modelReset);
        QSignalSpy dataChangedSpy(model, &WritableProxyModel::dataChanged);
        QSignalSpy rowsInsertedSpy(model, &WritableProxyModel::rowsInserted);

        QCOMPARE(model->dirty(), false);
        QCOMPARE(model->rowCount(), 10);


        QCOMPARE(model->setData(model->index(9, 0), "0", 0), true);
        QCOMPARE(model->setData(model->index(9, 0), "Token 0", 1), true);
        QCOMPARE(model->setData(model->index(9, 0), "community_0", 2), true);

        QCOMPARE(model->data(model->index(9, 0), 0), "0");
        QCOMPARE(model->data(model->index(9, 0), 1), "Token 0");
        QCOMPARE(model->data(model->index(9, 0), 2), "community_0");
        QCOMPARE(model->data(model->index(8, 0), 0), "9");
        QCOMPARE(model->data(model->index(8, 0), 1), "Token 9");
        QCOMPARE(model->data(model->index(8, 0), 2), "community_9");

        QCOMPARE(model->dirty(), true);
        QCOMPARE(model->rowCount(), 10);

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 3);
        QCOMPARE(rowsInsertedSpy.count(), 0);

        QCOMPARE(model->insertRows(10, 1), true);
        QCOMPARE(model->setData(model->index(10, 0), "0.1", 0), true);
        QCOMPARE(model->setData(model->index(10, 0), "Token 0.1", 1), true);
        QCOMPARE(model->setData(model->index(10, 0), "community_0.1", 2), true);

        QCOMPARE(model->dirty(), true);
        QCOMPARE(model->rowCount(), 11);

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 6);
        QCOMPARE(rowsInsertedSpy.count(), 1);

        delete sourceModel;

        QCOMPARE(model->dirty(), true);
        QCOMPARE(model->rowCount(), 0);

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 6);
        QCOMPARE(rowsInsertedSpy.count(), 1);

        QCOMPARE(model->data(model->index(0, 0), 0), {});
        QCOMPARE(model->data(model->index(0, 0), 1), {});
        QCOMPARE(model->data(model->index(0, 0), 2), {});

        QCOMPARE(model->setData(model->index(0, 0), "0.2", 0), false);
        QCOMPARE(model->setData(model->index(0, 0), "Token 0.2", 1), false);
        QCOMPARE(model->setData(model->index(0, 0), "community_0.2", 2), false);

        QCOMPARE(model->dirty(), true);
        QCOMPARE(model->rowCount(), 0);
        QCOMPARE(model->data(model->index(0, 0), 0), {});
        QCOMPARE(model->data(model->index(0, 0), 1), {});
        QCOMPARE(model->data(model->index(0, 0), 2), {});

        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 6);
        QCOMPARE(rowsInsertedSpy.count(), 1);

        QCOMPARE(model->insertRows(0, 1), false);
        QCOMPARE(model->setData(model->index(0, 0), "0.2", 0), false);
        QCOMPARE(model->setData(model->index(0, 0), "Token 0.2", 1), false);
        QCOMPARE(model->setData(model->index(0, 0), "community_0.2", 2), false);

        QCOMPARE(model->dirty(), true);
        QCOMPARE(model->rowCount(), 0);
        QCOMPARE(model->data(model->index(0, 0), 0), {});
        QCOMPARE(model->data(model->index(0, 0), 1), {});
        QCOMPARE(model->data(model->index(0, 0), 2), {});

        delete model;
    }

    void editedItemsWhenRowsAreInsertedAndRemovedTest()
    {
        TestModel source(QList<QPair<QString, QVariantList>> {
            { "id", { 1, 2, 3, 4 }}, { "name", { "a", "b", "c", "d" }}
        });

        WritableProxyModel model;
        model.setSourceModel(&source);

        QVERIFY(model.remove(0));
        QVERIFY(model.set(0, {{ "name", "b2" }}));

        const QVariantList expected { QVariantMap {{ "id", 2 }, { "name", "b2" }} };
        QCOMPARE(model.getEditedItems(), expected);

        QVERIFY(model.insert(0, {{ "id", 5 }, { "name", "e" }}));
        QVERIFY(model.insert(0, {{ "id", 6 }, { "name", "f" }}));
        QCOMPARE(model.getEditedItems(), expected);

        // edited and then removed
        QVERIFY(model.set(3, {{ "name", "c2" }}));
        QCOMPARE(model.getEditedItems().size(), 2);
        QVERIFY(model.remove(3));
        QCOMPARE(model.getEditedItems(), expected);
        QCOMPARE(model.getRemovedItems().size(), 2);
    }

    void manySourceRowsRemovedWhenSomeAreEditedTest_data()
    {
        QTest::addColumn<QList<int>>("editedRows");
        QTest::addColumn<int>("first");
        QTest::addColumn<int>("count");
        QTest::addColumn<QStringList>("expected");

        QTest::newRow("first") << QList<int> { 0 } << 0 << 5
                               << QStringList { "a*" };
        QTest::newRow("second") << QList<int> { 1 } << 0 << 5
                                << QStringList { "b*" };
        QTest::newRow("middle") << QList<int> { 2 } << 0 << 5
                                << QStringList { "c*" };
        QTest::newRow("last") << QList<int> { 4 } << 0 << 5
                              << QStringList { "e*" };
        QTest::newRow("two") << QList<int> { 1, 3 } << 0 << 5
                             << QStringList { "b*", "d*" };
        QTest::newRow("all") << QList<int> { 0, 1, 2, 3, 4 } << 0 << 5
                             << QStringList { "a*", "b*", "c*", "d*", "e*" };
        QTest::newRow("not all removed") << QList<int> { 2 } << 1 << 3
                                         << QStringList { "a", "c*", "e" };
    }

    void manySourceRowsRemovedWhenSomeAreEditedTest()
    {
        QFETCH(QList<int>, editedRows);
        QFETCH(int, first);
        QFETCH(int, count);
        QFETCH(QStringList, expected);

        TestSourceModel source({{ "name", { "a", "b", "c", "d", "e" }}});

        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);
        model.setSourceModel(&source);

        for (int row : editedRows) {
            const auto index = model.index(row, 0);
            QVERIFY(model.setData(index, index.data(0).toString() + "*", 0));
        }

        const auto names = [&model] {
            QStringList result;

            for (int i = 0; i < model.rowCount(); i++)
                result << model.index(i, 0).data(0).toString();

            return result;
        };

        // content restored only from the signals must be always up to date
        auto restored = names();

        connect(&model, &QAbstractItemModel::rowsRemoved, &model,
                [&](const QModelIndex&, int first, int last) {
            restored.remove(first, last - first + 1);
            QCOMPARE(names(), restored);
        });

        QSignalSpy insertedSpy(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);

        source.remove(first, count);

        QCOMPARE(names(), expected);
        QCOMPARE(restored, expected);
        QCOMPARE(insertedSpy.count(), 0);
        QCOMPARE(resetSpy.count(), 0);
        QCOMPARE(model.getRemovedItems().size(), 0);
        QCOMPARE(model.getInsertedItems().size(), editedRows.size());
        QCOMPARE(model.dirty(), true);
    }

    void dirtyNotChangedWhenSourceRowRemovedTest()
    {
        TestModel source(QList<QPair<QString, QVariantList>> {
            { "id", { 1, 2, 3, 4 }}, { "name", { "a", "b", "c", "d" }}
        });

        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);
        model.setSourceModel(&source);

        QSignalSpy dirtySpy(&model, &WritableProxyModel::dirtyChanged);

        // nothing modified
        source.remove(1);
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.dirty(), false);
        QCOMPARE(dirtySpy.count(), 0);

        // another row modified
        QVERIFY(model.setData(model.index(0, 0), 10, 0));
        QCOMPARE(model.dirty(), true);
        QCOMPARE(dirtySpy.count(), 1);

        source.remove(2);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.dirty(), true);
        QCOMPARE(dirtySpy.count(), 1);
    }

    void sourceDataChangesWhenProxyIsModifiedTest()
    {
        using Ranges = QList<std::pair<int, int>>;

        TestSourceModel source({
            { "name", { "a", "b", "c", "d", "e" }}, { "price", { "1", "2", "3", "4", "5" }}
        });

        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);
        model.setSourceModel(&source);

        Ranges ranges;
        connect(&model, &QAbstractItemModel::dataChanged, &model,
                [&ranges](const QModelIndex& topLeft, const QModelIndex& bottomRight) {
            ranges.append({ topLeft.row(), bottomRight.row() });
        });

        const auto changedRanges = [&ranges] { return std::exchange(ranges, {}); };

        // rows removed in the proxy: b c d e
        QVERIFY(model.remove(0));
        source.update(4, {{ 0, { "e2" }}});
        QCOMPARE(model.index(3, 0).data(0), "e2");
        QCOMPARE(changedRanges(), (Ranges {{ 3, 3 }}));

        source.update(0, {{ 0, { "a2" }}});
        QCOMPARE(changedRanges(), Ranges {});

        source.update(0, {{ 0, { "a", "b", "c", "d", "e" }}});
        QCOMPARE(changedRanges(), (Ranges {{ 0, 3 }}));

        // rows inserted in the proxy: b c - d e
        QVERIFY(model.insertRows(2, 1));
        source.update(3, {{ 0, { "d2" }}});
        QCOMPARE(model.index(3, 0).data(0), "d2");
        QCOMPARE(changedRanges(), (Ranges {{ 3, 3 }}));

        source.update(0, {{ 0, { "a", "b", "c", "d", "e" }}});
        QCOMPARE(changedRanges(), (Ranges {{ 0, 1 }, { 3, 4 }}));

        // single row before the edited one
        model.revert();
        QVERIFY(model.setData(model.index(1, 0), "x", 0));
        QCOMPARE(changedRanges(), (Ranges {{ 1, 1 }}));

        source.update(0, {{ 0, { "a3", "b3", "c3", "d3", "e3" }}});
        QCOMPARE(changedRanges(), (Ranges {{ 0, 0 }, { 2, 4 }}));

        // only some of the changed roles are overridden
        source.update(1, {{ 0, { "b4" }}, { 1, { "7" }}});
        QCOMPARE(model.index(1, 0).data(0), "x");
        QCOMPARE(model.index(1, 0).data(1), "7");
        QCOMPARE(changedRanges(), (Ranges {{ 1, 1 }}));

        // all changed roles are overridden
        QVERIFY(model.setData(model.index(1, 0), "8", 1));
        changedRanges();
        source.update(1, {{ 0, { "b5" }}, { 1, { "9" }}});
        QCOMPARE(changedRanges(), Ranges {});

        // no roles specified, everything might have changed
        emit source.dataChanged(source.index(0, 0), source.index(4, 0));
        QCOMPARE(changedRanges(), (Ranges {{ 0, 4 }}));
    }

    void layoutChangeOfNotifiedParentsTest()
    {
        TestModel source(QList<QPair<QString, QVariantList>> {
            { "id", { 1, 2, 3 }}, { "name", { "a", "b", "c" }}
        });

        // unlike sort(), re-sorting triggered by dataChanged is notified by
        // QSortFilterProxyModel with the root index as the changed parent
        QSortFilterProxyModel sorted;
        sorted.setSourceModel(&source);
        sorted.setSortRole(1);
        sorted.sort(0);

        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);
        model.setSourceModel(&sorted);

        QSignalSpy aboutToBeChangedSpy(&model, &QAbstractItemModel::layoutAboutToBeChanged);
        QSignalSpy changedSpy(&model, &QAbstractItemModel::layoutChanged);
        const QPersistentModelIndex index = model.index(0, 0);

        source.update(0, 1, "z");

        QCOMPARE(aboutToBeChangedSpy.count(), 1);
        QCOMPARE(changedSpy.count(), 1);
        QCOMPARE(index.row(), 2);
        QCOMPARE(index.data(0), 1);
    }

    void modifiedRowsRemovedWithinLayoutChangeTest()
    {
        TestModel source(QList<QPair<QString, QVariantList>> {
            { "id", { 1, 2, 3, 4 }}, { "name", { "a", "b", "c", "d" }}
        });

        WritableProxyModel model;
        model.setSourceModel(&source);

        const auto ids = [&model] {
            QVariantList ids;
            for (int i = 0; i < model.rowCount(); i++)
                ids << model.index(i, 0).data(0);
            return ids;
        };

        QVERIFY(model.remove(0));
        QVERIFY(model.insert(1, {{ "id", 5 }, { "name", "e" }}));
        QVERIFY(model.setData(model.index(2, 0), "edited", 1));
        QCOMPARE(ids(), QVariantList({ 2, 5, 3, 4 }));

        // both the removed and the edited row disappear
        source.removeEverySecond();

        QCOMPARE(ids(), QVariantList({ 2, 5, 4 }));
        QCOMPARE(model.getRemovedItems().size(), 0);
        QCOMPARE(model.getEditedItems().size(), 0);
        QCOMPARE(model.getInsertedItems().size(), 1);
        QCOMPARE(model.dirty(), true);

        // no modified rows left
        QVERIFY(model.remove(1));
        QVERIFY(model.remove(0));
        QCOMPARE(model.dirty(), true);

        source.removeEverySecond();
        QCOMPARE(ids(), QVariantList { 4 });
        QCOMPARE(model.dirty(), false);
    }

    void insertedRowsKeptWhenRowsRemovedWithinLayoutChangeTest()
    {
        TestModel source(QList<QPair<QString, QVariantList>> {
            { "id", { 1, 2, 3, 4 }}, { "name", { "a", "b", "c", "d" }}
        });

        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);
        model.setSourceModel(&source);

        QVERIFY(model.insert(0, {{ "id", 5 }, { "name", "e" }}));
        QVERIFY(model.insert(4, {{ "id", 6 }, { "name", "f" }}));
        QVERIFY(model.append({{ "id", 7 }, { "name", "g" }}));

        const auto ids = [&model] {
            QVariantList ids;
            for (int i = 0; i < model.rowCount(); i++)
                ids << model.index(i, 0).data(0);
            return ids;
        };

        QCOMPARE(ids(), QVariantList({ 5, 1, 2, 3, 6, 4, 7 }));

        const QPersistentModelIndex index4 = model.index(5, 0);
        const QPersistentModelIndex index5 = model.index(0, 0);
        const QPersistentModelIndex index6 = model.index(4, 0);
        const QPersistentModelIndex index7 = model.index(6, 0);

        source.removeEverySecond();
        QCOMPARE(ids(), QVariantList({ 5, 2, 4, 6, 7 }));
        QCOMPARE(index4.row(), 2);
        QCOMPARE(index5.row(), 0);
        QCOMPARE(index6.row(), 3);
        QCOMPARE(index7.row(), 4);
    }

    void sourceModelDestroyed()
    {
        auto source = std::make_unique<TestModel>(QList<QPair<QString, QVariantList>> {
            { "key", { "a", "b", "c" }}, { "name", { "n1", "n2", "n3" }}
        });

        WritableProxyModel model;
        model.setSourceModel(source.get());
        QCOMPARE(model.rowCount(), 3);

        QVERIFY(model.setData(model.index(1, 0), "edited", 1));
        QVERIFY(model.remove(0));
        QCOMPARE(model.dirty(), true);

        QSignalSpy aboutToBeResetSpy(&model, &QAbstractItemModel::modelAboutToBeReset);
        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);

        source.reset();

        // other users of the source model may be not notified yet
        QCOMPARE(aboutToBeResetSpy.count(), 0);

        QCoreApplication::processEvents();

        QCOMPARE(aboutToBeResetSpy.count(), 1);
        QCOMPARE(resetSpy.count(), 1);
        QCOMPARE(model.sourceModel(), nullptr);
        QCOMPARE(model.dirty(), false);
        QCOMPARE(model.rowCount(), 0);
    }

    void sourceModelDestroyedAndReplaced()
    {
        auto source = std::make_unique<TestModel>(QList<QPair<QString, QVariantList>> {
            { "key", { "a", "b", "c" }}, { "name", { "n1", "n2", "n3" }}
        });
        TestModel source2(QList<QPair<QString, QVariantList>> {
            { "key", { "a", "b" }}, { "name", { "n4", "n5" }}
        });

        WritableProxyModel model;
        model.setSourceModel(source.get());

        source.reset();
        model.setSourceModel(&source2);

        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
        QCoreApplication::processEvents();

        QCOMPARE(resetSpy.count(), 0);
        QCOMPARE(model.sourceModel(), &source2);
        QCOMPARE(model.rowCount(), 2);
    }

    void layoutChangeHintIsForwardedTest()
    {
        TestModel source(QList<QPair<QString, QVariantList>> {
            { "id", { 1, 2, 3 }}, { "name", { "a", "b", "c" }}
        });

        QSortFilterProxyModel sorted;
        sorted.setSourceModel(&source);
        sorted.setSortRole(1);
        sorted.sort(0);

        WritableProxyModel model;
        model.setSourceModel(&sorted);

        // rows inserted, edited and removed in the proxy don't matter
        QVERIFY(model.setData(model.index(0, 0), 10, 0));
        QVERIFY(model.remove(1));
        QCOMPARE(model.insert(2, {{ "id", 4 }, { "name", "d" }}), true);

        QSignalSpy aboutToBeChangedSpy(&model, &QAbstractItemModel::layoutAboutToBeChanged);
        QSignalSpy changedSpy(&model, &QAbstractItemModel::layoutChanged);
        const auto hint = [](const QSignalSpy& spy) {
            return spy.last().at(1).value<QAbstractItemModel::LayoutChangeHint>();
        };

        sorted.sort(0, Qt::DescendingOrder);

        QCOMPARE(aboutToBeChangedSpy.count(), 1);
        QCOMPARE(changedSpy.count(), 1);
        QCOMPARE(hint(aboutToBeChangedSpy), QAbstractItemModel::VerticalSortHint);
        QCOMPARE(hint(changedSpy), QAbstractItemModel::VerticalSortHint);
        QCOMPARE(model.index(0, 0).data(1), "c");

        // no hint from the source
        emit sorted.layoutAboutToBeChanged();
        emit sorted.layoutChanged();
        QCOMPARE(hint(aboutToBeChangedSpy), QAbstractItemModel::NoLayoutChangeHint);
        QCOMPARE(hint(changedSpy), QAbstractItemModel::NoLayoutChangeHint);
    }

    // Only top-level rows of a tree model are exposed
    void nestedRowsTest()
    {
        TreeModel source({ "A", "B" });

        WritableProxyModel model;
        QAbstractItemModelTester tester(&model);
        model.setSourceModel(&source);

        ModelSignalsSpy signalsSpy(&model);
        const auto parent = source.index(0, 0);

        for (int i = 0; i < 4; i++)
            source.insert(QString::number(i), i, parent);

        source.rename("x", source.index(1, 0, parent));
        source.rename("y", source.index(3, 0, parent));
        source.remove(0, parent);

        QCOMPARE(signalsSpy.count(), 0);
        QCOMPARE(model.rowCount(), 2);

        // changes of the top level are still handled
        source.rename("C", source.index(0, 0));
        QCOMPARE(signalsSpy.dataChangedSpy.count(), 1);
    }
};

QTEST_MAIN(TestWritableProxyModel)
#include "tst_WritableProxyModel.moc"
