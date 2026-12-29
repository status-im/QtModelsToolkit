#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>

#include <QJsonArray>
#include <QJsonObject>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QSortFilterProxyModel>

#include <qtmodelstoolkit/movablemodel.h>
#include <qtmodelstoolkit/snapshotmodel.h>

#include <qtmodelstoolkit/testing/listmodelwrapper.h>
#include <qtmodelstoolkit/testing/modelsignalsspy.h>
#include <qtmodelstoolkit/testing/modeltestutils.h>
#include <qtmodelstoolkit/testing/persistentindexestester.h>
#include <qtmodelstoolkit/testing/testmodel.h>
#include <qtmodelstoolkit/testing/treemodel.h>

#include <utility>

using namespace qtmt;

namespace {

// Model changing the whole content within the layout change
class LayoutChangingModel : public QAbstractListModel
{
public:
    explicit LayoutChangingModel(const QStringList& rows) : m_rows(rows) {}

    int rowCount(const QModelIndex& parent = {}) const override
    {
        return parent.isValid() ? 0 : m_rows.size();
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        return checkIndex(index, CheckIndexOption::IndexIsValid)
                && role == Qt::DisplayRole ? m_rows.at(index.row()) : QVariant{};
    }

    void setRows(const QStringList& rows)
    {
        emit layoutAboutToBeChanged();

        const auto previousRows = std::exchange(m_rows, rows);
        const auto from = persistentIndexList();
        QModelIndexList to;

        for (const auto& persistentIndex : from)
            to << index(rows.indexOf(previousRows.at(persistentIndex.row())));

        changePersistentIndexList(from, to);

        emit layoutChanged();
    }

    void insert(int row, const QString& value)
    {
        beginInsertRows({}, row, row);
        m_rows.insert(row, value);
        endInsertRows();
    }

    void remove(int row)
    {
        beginRemoveRows({}, row, row);
        m_rows.removeAt(row);
        endRemoveRows();
    }

private:
    QStringList m_rows;
};

QStringList rows(const QAbstractItemModel& model)
{
    QStringList rows;

    for (int i = 0; i < model.rowCount(); i++)
        rows << model.index(i, 0).data().toString();

    return rows;
}

} // unnamed namespace

class TestMovableModel : public QObject
{
    Q_OBJECT

    int roleForName(const QHash<int, QByteArray>& roles,
                    const QByteArray& name) const
    {
        auto keys = roles.keys(name);

        if (keys.empty())
            return -1;

        return keys.first();
    }

    static constexpr QModelIndex InvalidIdx{};

private slots:
    void initializationTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);

        QCOMPARE(model.synced(), true);
        QVERIFY(isSame(&model, sourceModel));
    }

    void desyncOrderTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);

        QSignalSpy syncedChangedSpy(&model, &MovableModel::syncedChanged);
        model.desyncOrder();

        QCOMPARE(syncedChangedSpy.count(), 1);
        QCOMPARE(model.synced(), false);
        QVERIFY(isSame(&model, sourceModel));

        model.setSourceModel(nullptr);
        QCOMPARE(syncedChangedSpy.count(), 2);
        QCOMPARE(model.synced(), true);
        QCOMPARE(model.rowCount(), 0);
    }

    void desyncOrderWhenDesyncedTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);

        // a2, b1, a1, c1, c2, c3
        model.move(0, 2);

        QVector<int> expectedOrder = {1, 2, 0, 3, 4, 5};
        QCOMPARE(model.order(), expectedOrder);

        {
            ModelSignalsSpy signalsSpy(&model);
            QSignalSpy syncedChangedSpy(&model, &MovableModel::syncedChanged);

            model.desyncOrder();

            QCOMPARE(signalsSpy.count(), 0);
            QCOMPARE(syncedChangedSpy.count(), 0);
            QCOMPARE(model.synced(), false);
            QCOMPARE(model.rowCount(), 6);
            QCOMPARE(model.order(), expectedOrder);
        }
        {
            ModelSignalsSpy signalsSpy(&model);

            sourceModel.insert(6, QJsonObject {{ "name", "D" },
                                               { "subname", "d1" }});

            QCOMPARE(signalsSpy.count(), 2);
            QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 1);
            QCOMPARE(signalsSpy.rowsInsertedSpy.at(0).at(1), 6);
            QCOMPARE(signalsSpy.rowsInsertedSpy.at(0).at(2), 6);

            expectedOrder = {1, 2, 0, 3, 4, 5, 6};
            QCOMPARE(model.order(), expectedOrder);
        }
        {
            ModelSignalsSpy signalsSpy(&model);

            sourceModel.remove(0);

            QCOMPARE(signalsSpy.count(), 2);
            QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 1);
            QCOMPARE(signalsSpy.rowsRemovedSpy.at(0).at(1), 2);
            QCOMPARE(signalsSpy.rowsRemovedSpy.at(0).at(2), 2);

            expectedOrder = {0, 1, 2, 3, 4, 5};
            QCOMPARE(model.order(), expectedOrder);
        }

        ListModelWrapper expected(engine, R"([
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" },
            { "name": "D", "subname": "d1" }
        ])");

        QVERIFY(isSame(&model, expected));
    }

    void syncedChangedTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);

        auto role = roleForName(model.roleNames(), "subname");

        // content of the model as seen by the syncedChanged handler
        QStringList seen;

        connect(&model, &MovableModel::syncedChanged, &model, [&] {
            QStringList content;

            for (int i = 0; i < model.rowCount(); i++)
                content << model.index(i, 0).data(role).toString();

            seen << content.join(",");
        });

        model.desyncOrder();
        QCOMPARE(seen, QStringList{ "a1,a2,b1" });

        model.syncOrder();
        QCOMPARE(seen, (QStringList{ "a1,a2,b1", "a1,a2,b1" }));

        // implicit desync is notified when rows are already moved
        model.move(0, 2);
        QCOMPARE(seen, (QStringList{ "a1,a2,b1", "a1,a2,b1", "a2,b1,a1" }));

        // already desynced
        model.move(0, 2);
        QCOMPARE(seen.count(), 3);
    }

    void syncOrderOnSyncedChangedTest()
    {
        TestModel sourceModel({
            { "name", { "A", "A", "B" }},
            { "subname", { "a1", "a2", "b1" }}
        });

        MovableModel model;
        QAbstractItemModelTester tester(&model);
        model.setSourceModel(&sourceModel);

        connect(&model, &MovableModel::syncedChanged, &model, [&] {
            if (!model.synced())
                model.syncOrder();
        });

        const QPersistentModelIndex persistentIndex = model.index(0, 0);
        QSignalSpy syncedChangedSpy(&model, &MovableModel::syncedChanged);
        QSignalSpy rowsMovedSpy(&model, &MovableModel::rowsMoved);

        model.move(0, 2);

        QCOMPARE(rowsMovedSpy.count(), 1);
        QCOMPARE(syncedChangedSpy.count(), 2);
        QVERIFY(model.synced());
        QVERIFY(isSame(&model, &sourceModel));
        QCOMPARE(persistentIndex.row(), 0);

        // changes of the source are followed as usual
        sourceModel.append({ "C", "c1" });
        sourceModel.invert();
        QVERIFY(isSame(&model, &sourceModel));

        // synced again before desyncing was notified
        model.disconnect(&model);
        syncedChangedSpy.clear();
        connect(&model, &MovableModel::rowsMoved, &model, &MovableModel::syncOrder);

        model.move(0, 2);
        QVERIFY(model.synced());
        QVERIFY(isSame(&model, &sourceModel));
        QCOMPARE(syncedChangedSpy.count(), 1);
    }

    void sourceModelDestroyedTest_data()
    {
        QTest::addColumn<bool>("desynced");

        QTest::newRow("synced") << false;
        QTest::newRow("desynced") << true;
    }

    void sourceModelDestroyedTest()
    {
        QFETCH(bool, desynced);

        auto sourceModel = std::make_unique<TestModel>(
            QList<QPair<QString, QVariantList>> {
                { "name", { "a", "b", "c" }}
            });

        MovableModel model;
        model.setSourceModel(sourceModel.get());

        if (desynced)
            model.move(0, 2);

        ModelSignalsSpy signalsSpy(&model);
        QSignalSpy sourceModelChangedSpy(
                    &model, &MovableModel::sourceModelChanged);
        QSignalSpy syncedChangedSpy(&model, &MovableModel::syncedChanged);

        sourceModel.reset();

        // other users of the source model may be not notified yet, so the
        // model is cleared asynchronously
        QCOMPARE(signalsSpy.count(), 0);

        QCoreApplication::processEvents();

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
        QCOMPARE(signalsSpy.modelResetSpy.count(), 1);
        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(syncedChangedSpy.count(), desynced ? 1 : 0);

        QCOMPARE(model.sourceModel(), nullptr);
        QCOMPARE(model.synced(), true);
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.order(), QVector<int>{});
    }

    void sourceModelDestroyedAndReplacedTest()
    {
        auto sourceModel = std::make_unique<TestModel>(
            QList<QPair<QString, QVariantList>> {
                { "name", { "a", "b", "c" }}
            });

        TestModel sourceModel2(QList<QPair<QString, QVariantList>> {
            { "name", { "d", "e" }}
        });

        MovableModel model;
        model.setSourceModel(sourceModel.get());
        model.move(0, 2);

        sourceModel.reset();
        model.setSourceModel(&sourceModel2);

        ModelSignalsSpy signalsSpy(&model);
        QSignalSpy sourceModelChangedSpy(
                    &model, &MovableModel::sourceModelChanged);

        QCoreApplication::processEvents();

        QCOMPARE(signalsSpy.count(), 0);
        QCOMPARE(sourceModelChangedSpy.count(), 0);
        QCOMPARE(model.sourceModel(), &sourceModel2);
        QVERIFY(isSame(&model, &sourceModel2));
    }

    void sourceModelResetWhenDesyncedTest()
    {
        TestModel sourceModel(QList<QPair<QString, QVariantList>> {
            { "name", { "a", "b", "c" }}
        });

        MovableModel model;
        model.setSourceModel(&sourceModel);
        model.move(0, 2);

        ModelSignalsSpy signalsSpy(&model);
        QSignalSpy syncedChangedSpy(&model, &MovableModel::syncedChanged);

        sourceModel.reset(QList<QPair<QString, QVariantList>> {
            { "name", { "d", "e" }}
        });

        // only reset signals, without nested layout change
        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
        QCOMPARE(signalsSpy.modelResetSpy.count(), 1);

        QCOMPARE(syncedChangedSpy.count(), 1);
        QCOMPARE(model.synced(), true);
        QCOMPARE(model.order(), (QVector<int>{0, 1}));
        QVERIFY(isSame(&model, &sourceModel));
    }

    void moveDownTest()
    {
        QQmlEngine engine;

        auto source = R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])";

        ListModelWrapper sourceModel(engine, source);
        ListModelWrapper sourceModelCopy(engine, source);

        MovableModel model;
        model.setSourceModel(sourceModel);
        model.desyncOrder();

        ModelSignalsSpy signalsSpy(&model);
        ModelSignalsSpy referenceSignalsSpy(sourceModelCopy);

        model.move(0, 2, 2);
        sourceModelCopy.move(0, 2, 2);

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(referenceSignalsSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsAboutToBeMovedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsMovedSpy.count(), 1);
        QCOMPARE(referenceSignalsSpy.rowsAboutToBeMovedSpy.count(), 1);
        QCOMPARE(referenceSignalsSpy.rowsMovedSpy.count(), 1);

        QCOMPARE(signalsSpy.rowsAboutToBeMovedSpy.first(),
                 referenceSignalsSpy.rowsAboutToBeMovedSpy.first());
        QCOMPARE(signalsSpy.rowsMovedSpy.first(),
                 referenceSignalsSpy.rowsMovedSpy.first());

        ListModelWrapper expected(engine, R"([
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        QVERIFY(isSame(sourceModelCopy, expected));
        QVERIFY(isSame(&model, expected));
        QVERIFY(isSame(&model, sourceModelCopy));
    }

    void moveUpTest()
    {
        QQmlEngine engine;

        auto source = R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])";

        ListModelWrapper sourceModel(engine, source);
        ListModelWrapper sourceModelCopy(engine, source);

        MovableModel model;
        model.setSourceModel(sourceModel);
        model.desyncOrder();

        ModelSignalsSpy signalsSpy(&model);
        ModelSignalsSpy referenceSignalsSpy(sourceModelCopy);

        model.move(3, 1, 2);
        sourceModelCopy.move(3, 1, 2);

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(referenceSignalsSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsAboutToBeMovedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsMovedSpy.count(), 1);
        QCOMPARE(referenceSignalsSpy.rowsAboutToBeMovedSpy.count(), 1);
        QCOMPARE(referenceSignalsSpy.rowsMovedSpy.count(), 1);

        QCOMPARE(signalsSpy.rowsAboutToBeMovedSpy.first(),
                 referenceSignalsSpy.rowsAboutToBeMovedSpy.first());
        QCOMPARE(signalsSpy.rowsMovedSpy.first(),
                 referenceSignalsSpy.rowsMovedSpy.first());

        ListModelWrapper expected(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c3" }
        ])");

        QVERIFY(isSame(sourceModelCopy, expected));
        QVERIFY(isSame(&model, expected));
        QVERIFY(isSame(&model, sourceModelCopy));
    }

    void moveToEndTest()
    {
        QQmlEngine engine;

        auto source = R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])";

        ListModelWrapper sourceModel(engine, source);
        ListModelWrapper sourceModelCopy(engine, source);

        MovableModel model;
        model.setSourceModel(sourceModel);
        model.desyncOrder();

        ModelSignalsSpy signalsSpy(&model);
        ModelSignalsSpy referenceSignalsSpy(sourceModelCopy);

        model.move(1, 4, 2);
        sourceModelCopy.move(1, 4, 2);

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(referenceSignalsSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsAboutToBeMovedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsMovedSpy.count(), 1);
        QCOMPARE(referenceSignalsSpy.rowsAboutToBeMovedSpy.count(), 1);
        QCOMPARE(referenceSignalsSpy.rowsMovedSpy.count(), 1);

        ListModelWrapper expected(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" }
        ])");

        QVERIFY(isSame(sourceModelCopy, expected));
        QVERIFY(isSame(&model, expected));
        QVERIFY(isSame(&model, sourceModelCopy));
    }

    void moveToBeginningTest()
    {
        QQmlEngine engine;

        auto source = R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])";

        ListModelWrapper sourceModel(engine, source);
        ListModelWrapper sourceModelCopy(engine, source);

        MovableModel model;
        model.setSourceModel(sourceModel);
        model.desyncOrder();

        ModelSignalsSpy signalsSpy(&model);
        ModelSignalsSpy referenceSignalsSpy(sourceModelCopy);

        model.move(3, 0, 3);
        sourceModelCopy.move(3, 0, 3);

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(referenceSignalsSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsAboutToBeMovedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsMovedSpy.count(), 1);
        QCOMPARE(referenceSignalsSpy.rowsAboutToBeMovedSpy.count(), 1);
        QCOMPARE(referenceSignalsSpy.rowsMovedSpy.count(), 1);

        ListModelWrapper expected(engine, R"([
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" },
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" }
        ])");

        QVERIFY(isSame(sourceModelCopy, expected));
        QVERIFY(isSame(&model, expected));
        QVERIFY(isSame(&model, sourceModelCopy));
    }

    void sortingTest()
    {
        QQmlEngine engine;

        auto source = R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])";

        ListModelWrapper sourceModel(engine, source);
        ListModelWrapper sourceModelCopy(engine, source);

        QSortFilterProxyModel sfpm;
        sfpm.setSourceModel(sourceModel);

        MovableModel model;
        model.setSourceModel(&sfpm);
        model.desyncOrder();

        model.move(2, 1);
        sourceModelCopy.move(2, 1);

        ModelSignalsSpy signalsSpy(&model);
        PersistentIndexesTester indexesTester(&model);

        sfpm.setSortRole(1);
        sfpm.sort(0, Qt::DescendingOrder);

        ListModelWrapper expectedSorted(engine, R"([
            { "name": "C", "subname": "c3" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c1" },
            { "name": "B", "subname": "b1" },
            { "name": "A", "subname": "a2" },
            { "name": "A", "subname": "a1" }
        ])");

        QCOMPARE(signalsSpy.count(), 0);

        QCOMPARE(sfpm.roleNames().value(1), "subname");
        QVERIFY(isSame(&sfpm, expectedSorted));
        QVERIFY(isSame(&model, sourceModelCopy));
        QVERIFY(indexesTester.compare());
    }

    void insertionTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);
        model.desyncOrder();
        model.move(4, 1);

        SnapshotModel snapshot(model);

        QObject context;
        connect(&model, &QAbstractItemModel::rowsAboutToBeInserted, &context,
                [m = &model, s = &snapshot] {
            QVERIFY(isSame(m, s));
        });

        ModelSignalsSpy signalsSpy(&model);

        sourceModel.insert(3, QJsonArray {
            QJsonObject {{ "name", "D"}, { "subname", "d1" }},
            QJsonObject {{ "name", "D"}, { "subname", "d2" }}
        });

        ListModelWrapper expected(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "C", "subname": "c2" },
            { "name": "A", "subname": "a2" },
            { "name": "D", "subname": "d1" },
            { "name": "D", "subname": "d2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c3" }
        ])");

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 1);

        QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.first().at(0), QModelIndex{});
        QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.first().at(1), 3);
        QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.first().at(2), 4);

        QCOMPARE(signalsSpy.rowsInsertedSpy.first().at(0), QModelIndex{});
        QCOMPARE(signalsSpy.rowsInsertedSpy.first().at(1), 3);
        QCOMPARE(signalsSpy.rowsInsertedSpy.first().at(2), 4);

        QVERIFY(isSame(&model, expected));
    }

    void removalTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);
        model.move(3, 0, 3);

        ListModelWrapper expectedIntermediate(engine, R"([
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" },
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" }
        ])");

        QVERIFY(isSame(&model, expectedIntermediate));

        ModelSignalsSpy signalsSpy(&model);

        sourceModel.remove(1, 4);

        ListModelWrapper expected(engine, R"([
            { "name": "C", "subname": "c3" },
            { "name": "A", "subname": "a1" }
        ])");

        QVERIFY(isSame(&model, expected));

        QCOMPARE(signalsSpy.count(), 4);
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 2);

        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(1), 4);
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(2), 5);

        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(1).at(0), QModelIndex{});
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(1).at(1), 0);
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(1).at(2), 1);

        QCOMPARE(signalsSpy.rowsRemovedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(signalsSpy.rowsRemovedSpy.at(0).at(1), 4);
        QCOMPARE(signalsSpy.rowsRemovedSpy.at(0).at(2), 5);

        QCOMPARE(signalsSpy.rowsRemovedSpy.at(1).at(0), QModelIndex{});
        QCOMPARE(signalsSpy.rowsRemovedSpy.at(1).at(1), 0);
        QCOMPARE(signalsSpy.rowsRemovedSpy.at(1).at(2), 1);
    }

    void removalOfScatteredRowsTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);

        // a1, b1, c1, a2, c2, c3
        model.move(1, 3);

        ModelSignalsSpy signalsSpy(&model);

        // a1 and a2 are adjacent in the source but not in the proxy
        sourceModel.remove(0, 2);

        ListModelWrapper expected(engine, R"([
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        QCOMPARE(model.rowCount(), 4);
        QVERIFY(isSame(&model, expected));

        QCOMPARE(signalsSpy.count(), 4);
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 2);

        QCOMPARE(signalsSpy.rowsRemovedSpy.at(0).at(1), 3);
        QCOMPARE(signalsSpy.rowsRemovedSpy.at(0).at(2), 3);

        QCOMPARE(signalsSpy.rowsRemovedSpy.at(1).at(1), 0);
        QCOMPARE(signalsSpy.rowsRemovedSpy.at(1).at(2), 0);
    }

    void sourceLayoutChangeWhenDesyncedTest_data()
    {
        QTest::addColumn<QStringList>("sourceRows");
        QTest::addColumn<QStringList>("expectedRows");
        QTest::addColumn<int>("removals");
        QTest::addColumn<int>("insertions");

        // rows before the change: b, c, d, a
        QTest::newRow("reordered") << QStringList{"d", "c", "b", "a"}
                                   << QStringList{"b", "c", "d", "a"} << 0 << 0;
        QTest::newRow("removed") << QStringList{"d", "b"}
                                 << QStringList{"b", "d"} << 2 << 0;
        QTest::newRow("all removed") << QStringList{} << QStringList{} << 1 << 0;
        QTest::newRow("added") << QStringList{"x", "a", "b", "y", "c", "d"}
                               << QStringList{"b", "c", "d", "a", "x", "y"}
                               << 0 << 1;
        QTest::newRow("replaced") << QStringList{"x", "b", "y", "d"}
                                  << QStringList{"b", "d", "x", "y"} << 2 << 1;
    }

    void sourceLayoutChangeWhenDesyncedTest()
    {
        QFETCH(QStringList, sourceRows);
        QFETCH(QStringList, expectedRows);
        QFETCH(int, removals);
        QFETCH(int, insertions);

        LayoutChangingModel sourceModel({"a", "b", "c", "d"});

        MovableModel model;
        QAbstractItemModelTester tester(&model);

        model.setSourceModel(&sourceModel);
        model.move(0, 3);
        QCOMPARE(rows(model), QStringList({"b", "c", "d", "a"}));

        const QPersistentModelIndex indexB = model.index(0, 0);
        const QPersistentModelIndex indexC = model.index(1, 0);

        ModelSignalsSpy signalsSpy(&model);
        sourceModel.setRows(sourceRows);

        QCOMPARE(rows(model), expectedRows);
        QCOMPARE(signalsSpy.rowsRemovedSpy.count(), removals);
        QCOMPARE(signalsSpy.rowsInsertedSpy.count(), insertions);
        QCOMPARE(signalsSpy.count(), 2 * (removals + insertions));
        QCOMPARE(model.synced(), false);

        QCOMPARE(indexB.row(), expectedRows.indexOf("b"));
        QCOMPARE(indexC.row(), expectedRows.indexOf("c"));

        // further changes are handled properly
        sourceModel.insert(sourceModel.rowCount(), "last");
        QCOMPARE(rows(model), expectedRows + QStringList{"last"});

        sourceModel.insert(0, "first");
        QCOMPARE(rows(model), QStringList{"first"} + expectedRows
                 + QStringList{"last"});

        sourceModel.remove(sourceModel.rowCount() - 1);
        QCOMPARE(rows(model), QStringList{"first"} + expectedRows);

        model.syncOrder();
        QCOMPARE(rows(model), QStringList{"first"} + sourceRows);
    }

    void replacingSourceDuringSourceLayoutChangeTest()
    {
        LayoutChangingModel sourceModel({"a", "b", "c", "d"});
        LayoutChangingModel otherSourceModel({"x", "y"});

        MovableModel model;
        model.setSourceModel(&sourceModel);
        model.move(0, 3);

        connect(&model, &MovableModel::rowsRemoved, &model, [&] {
            model.setSourceModel(&otherSourceModel);
        });

        sourceModel.setRows({"e", "b", "f", "d"});

        QCOMPARE(model.synced(), true);
        QCOMPARE(rows(model), QStringList({"x", "y"}));

        model.move(0, 1);
        QCOMPARE(rows(model), QStringList({"y", "x"}));
    }

    void reorderingWhenRowsAreChangingTest_data()
    {
        QTest::addColumn<QString>("operation");
        QTest::addColumn<QString>("signal");
        QTest::addColumn<QStringList>("expectedRows");

        // rows before the operation: b, c, d, a
        const QStringList removed{"c", "d", "a"};
        const QStringList inserted{"b", "x", "c", "d", "a"};
        const QStringList replaced{"b", "d", "x", "y"};
        const QStringList moved{"c", "d", "b", "a"};

        QTest::newRow("removal, before") << "remove" << "rowsAboutToBeRemoved" << removed;
        QTest::newRow("removal, after") << "remove" << "rowsRemoved" << removed;
        QTest::newRow("insertion, before") << "insert" << "rowsAboutToBeInserted" << inserted;
        QTest::newRow("layout change, before removal") << "replace" << "rowsAboutToBeRemoved" << replaced;
        QTest::newRow("layout change, after removal") << "replace" << "rowsRemoved" << replaced;
        QTest::newRow("layout change, before insertion") << "replace" << "rowsAboutToBeInserted" << replaced;
        QTest::newRow("move, before") << "move" << "rowsAboutToBeMoved" << moved;
    }

    void reorderingWhenRowsAreChangingTest()
    {
        QFETCH(QString, operation);
        QFETCH(QString, signal);
        QFETCH(QStringList, expectedRows);

        LayoutChangingModel sourceModel({"a", "b", "c", "d"});

        MovableModel model;
        model.setSourceModel(&sourceModel);
        model.move(0, 3);

        bool called = false;

        const auto callOn = [&](const QString& name, auto signalPtr) {
            if (name != signal)
                return;

            connect(&model, signalPtr, &model, [&] {
                if (std::exchange(called, true))
                    return;

                model.syncOrder();
                model.move(0, 1);
            });
        };

        callOn("rowsAboutToBeRemoved", &MovableModel::rowsAboutToBeRemoved);
        callOn("rowsRemoved", &MovableModel::rowsRemoved);
        callOn("rowsAboutToBeInserted", &MovableModel::rowsAboutToBeInserted);
        callOn("rowsAboutToBeMoved", &MovableModel::rowsAboutToBeMoved);

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(
                                 R"(^MovableModel: syncOrder\(\) cannot be called)"));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(
                                 R"(^MovableModel: move\(\) cannot be called)"));

        if (operation == "remove")
            sourceModel.remove(1);
        else if (operation == "insert")
            sourceModel.insert(1, "x");
        else if (operation == "replace")
            sourceModel.setRows({"x", "b", "y", "d"});
        else
            model.move(0, 2);

        QVERIFY(called);
        QCOMPARE(model.synced(), false);
        QCOMPARE(rows(model), expectedRows);

        // allowed when the change is finished
        model.move(0, 1);
        QCOMPARE(rows(model).mid(0, 2),
                 QStringList({expectedRows.at(1), expectedRows.at(0)}));

        model.syncOrder();
        QCOMPARE(model.synced(), true);
        QCOMPARE(rows(model), rows(sourceModel));
    }

    void reorderingAfterChangeOfRowsTest()
    {
        LayoutChangingModel sourceModel({"a", "b", "c", "d"});

        MovableModel model;
        model.setSourceModel(&sourceModel);

        QTest::failOnWarning(QRegularExpression(".*"));

        // the change is already finished in these handlers
        connect(&model, &MovableModel::rowsInserted, &model,
                &MovableModel::syncOrder);
        connect(&model, &MovableModel::rowsMoved, &model,
                &MovableModel::syncOrder);

        model.move(0, 3);
        QCOMPARE(model.synced(), true);
        QCOMPARE(rows(model), QStringList({"a", "b", "c", "d"}));

        model.desyncOrder();
        sourceModel.insert(1, "x");
        QCOMPARE(model.synced(), true);
        QCOMPARE(rows(model), QStringList({"a", "x", "b", "c", "d"}));

        model.desyncOrder();
        sourceModel.setRows({"a", "y", "x", "b", "c", "d"});
        QCOMPARE(model.synced(), true);
        QCOMPARE(rows(model), QStringList({"a", "y", "x", "b", "c", "d"}));
    }

    void dataChangeWhenSyncedTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);

        ModelSignalsSpy signalsSpy(&model);

        sourceModel.setProperty(1, "subname", "a2_");

        ListModelWrapper expected(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2_" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        auto subnameRole = roleForName(model.roleNames(), "subname");

        QCOMPARE(signalsSpy.count(), 1);
        QCOMPARE(signalsSpy.dataChangedSpy.count(), 1);
        QCOMPARE(signalsSpy.dataChangedSpy.first().at(0).toModelIndex(), model.index(1));
        QCOMPARE(signalsSpy.dataChangedSpy.first().at(1), model.index(1));
        QCOMPARE(signalsSpy.dataChangedSpy.first().at(2).value<QVector<int>>(),
                 {subnameRole});

        QVERIFY(isSame(&model, expected));
    }

    void dataChangeWhenDesyncedTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);
        model.desyncOrder();

        ModelSignalsSpy signalsSpy(&model);

        sourceModel.setProperty(1, "subname", "a2_");

        ListModelWrapper expected(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2_" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        auto subnameRole = roleForName(model.roleNames(), "subname");

        QCOMPARE(signalsSpy.count(), 1);
        QCOMPARE(signalsSpy.dataChangedSpy.count(), 1);
        QCOMPARE(signalsSpy.dataChangedSpy.first().at(0), model.index(1));
        QCOMPARE(signalsSpy.dataChangedSpy.first().at(1), model.index(1));
        QCOMPARE(signalsSpy.dataChangedSpy.first().at(2).value<QVector<int>>(),
                 {subnameRole});

        QVERIFY(isSame(&model, expected));
    }

    void dataChangeRangeWhenDesyncedTest_data()
    {
        QTest::addColumn<int>("sourceFirst");
        QTest::addColumn<int>("sourceLast");
        QTest::addColumn<int>("expectedFirst");
        QTest::addColumn<int>("expectedLast");

        // order of the source: a, b, c, d, e, order of the model: b, c, d, a, e
        QTest::newRow("moved row") << 0 << 0 << 3 << 3;
        QTest::newRow("adjacent rows") << 1 << 2 << 0 << 1;
        QTest::newRow("scattered rows") << 0 << 1 << 0 << 3;
        QTest::newRow("last row") << 4 << 4 << 4 << 4;
        QTest::newRow("all rows") << 0 << 4 << 0 << 4;
    }

    void dataChangeRangeWhenDesyncedTest()
    {
        QFETCH(int, sourceFirst);
        QFETCH(int, sourceLast);
        QFETCH(int, expectedFirst);
        QFETCH(int, expectedLast);

        LayoutChangingModel sourceModel({"a", "b", "c", "d", "e"});

        MovableModel model;
        model.setSourceModel(&sourceModel);
        model.move(0, 3);
        QCOMPARE(rows(model), QStringList({"b", "c", "d", "a", "e"}));

        ModelSignalsSpy signalsSpy(&model);

        emit sourceModel.dataChanged(sourceModel.index(sourceFirst, 0),
                                     sourceModel.index(sourceLast, 0),
                                     {Qt::DisplayRole});

        QCOMPARE(signalsSpy.count(), 1);
        QCOMPARE(signalsSpy.dataChangedSpy.count(), 1);

        const auto arguments = signalsSpy.dataChangedSpy.first();
        QCOMPARE(arguments.at(0), model.index(expectedFirst, 0));
        QCOMPARE(arguments.at(1), model.index(expectedLast, 0));
        QCOMPARE(arguments.at(2).value<QVector<int>>(), {Qt::DisplayRole});
    }

    void orderTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);

        QVector<int> expectedOrder = {0, 1, 2, 3, 4, 5};
        QCOMPARE(model.order(), expectedOrder);

        sourceModel.move(0, 1);
        QCOMPARE(model.order(), expectedOrder);

        sourceModel.move(0, 1); // restore original source order
        model.move(0, 1);
        expectedOrder = {1, 0, 2, 3, 4, 5};
        QCOMPARE(model.order(), expectedOrder);

        sourceModel.move(0, 1);
        expectedOrder = {0, 1, 2, 3, 4, 5};
        QCOMPARE(model.order(), expectedOrder);

        sourceModel.move(0, 1); // restore original source order
        model.move(0, 1);
        expectedOrder = {0, 1, 2, 3, 4, 5};
        QCOMPARE(model.order(), expectedOrder);

        model.move(1, 3, 2);
        expectedOrder = {0, 3, 4, 1, 2, 5};
        QCOMPARE(model.order(), expectedOrder);

        sourceModel.remove(4);
        expectedOrder = {0, 3, 1, 2, 4};
        QCOMPARE(model.order(), expectedOrder);
    }

    void invalidMoveTest()
    {
        QQmlEngine engine;

        ListModelWrapper sourceModel(engine, R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])");

        MovableModel model;
        model.setSourceModel(sourceModel);

        {
            QTest::ignoreMessage(QtWarningMsg,
                                 "MovableModel: move: out of range");
            model.move(2, -1);
        }
        {
            QTest::ignoreMessage(QtWarningMsg,
                                 "MovableModel: move: out of range");
            model.move(-2, 1);
        }
        {
            QTest::ignoreMessage(QtWarningMsg,
                                 "MovableModel: move: out of range");
            model.move(5, 0, 2);
        }
        {
            QTest::ignoreMessage(QtWarningMsg,
                                 "MovableModel: move: out of range");
            model.move(0, 5, 2);
        }

        // QTest::failOnWarning(QRegularExpression(".?")); // Qt 6.3
        sourceModel.move(0, 0, 2);
    }

    void resetSourceTest() {
        QQmlEngine engine;

        auto source1 = R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])";

        auto source2 = R"([
            { "name_": "A", "subname_": "a1" },
            { "name_": "A", "subname_": "a2" }
        ])";

        ListModelWrapper sourceModel1(engine, source1);
        ListModelWrapper sourceModel2(engine, source2);

        MovableModel model;
        model.setSourceModel(sourceModel1);
        model.desyncOrder();

        QCOMPARE(model.synced(), false);

        ModelSignalsSpy signalsSpy(&model);
        QSignalSpy syncedChangedSpy(&model, &MovableModel::syncedChanged);

        model.setSourceModel(sourceModel2);

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
        QCOMPARE(signalsSpy.modelResetSpy.count(), 1);


        QCOMPARE(syncedChangedSpy.count(), 1);
        QCOMPARE(model.synced(), true);
        QCOMPARE(model.rowCount(), 2);

        QVERIFY(isSame(&model, sourceModel2));
    }

    void syncOrderTest()
    {
        QQmlEngine engine;

        auto source = R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])";

        ListModelWrapper sourceModel(engine, source);
        MovableModel model;

        {
            ModelSignalsSpy signalsSpy(&model);
            model.syncOrder();
            QCOMPARE(signalsSpy.count(), 0);
        }

        {
            ModelSignalsSpy signalsSpy(&model);
            model.setSourceModel(sourceModel);
            QCOMPARE(signalsSpy.count(), 2);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 1);
        }

        {
            ModelSignalsSpy signalsSpy(&model);
            model.syncOrder();
            QCOMPARE(signalsSpy.count(), 0); //already synced
        }

        PersistentIndexesTester indexesTester(&model);

        model.desyncOrder();
        sourceModel.move(0, 2, 2);

        QVERIFY(isNotSame(&model, sourceModel));

        ModelSignalsSpy signalsSpy(&model);
        QSignalSpy syncedChangedSpy(&model, &MovableModel::syncedChanged);

        model.syncOrder();

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.layoutAboutToBeChangedSpy.count(), 1);
        QCOMPARE(signalsSpy.layoutChangedSpy.count(), 1);

        QCOMPARE(syncedChangedSpy.count(), 1);
        QCOMPARE(model.synced(), true);

        QVERIFY(isSame(&model, sourceModel));
        QVERIFY(indexesTester.compare());
    }

    void sortingSyncedTest()
    {
        QQmlEngine engine;

        auto source = R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])";

        ListModelWrapper sourceModel(engine, source);

        QSortFilterProxyModel sfpm;
        sfpm.setSourceModel(sourceModel);

        MovableModel model;
        model.setSourceModel(&sfpm);

        ModelSignalsSpy signalsSpy(&model);
        ModelSignalsSpy signalsSpySfpm(&sfpm);

        PersistentIndexesTester indexesTester(&model);

        sfpm.setSortRole(1);
        sfpm.sort(0, Qt::DescendingOrder);

        ListModelWrapper expectedSorted(engine, R"([
            { "name": "C", "subname": "c3" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c1" },
            { "name": "B", "subname": "b1" },
            { "name": "A", "subname": "a2" },
            { "name": "A", "subname": "a1" }
        ])");

        QVERIFY(isSame(&sfpm, expectedSorted));

        QCOMPARE(model.synced(), true);
        QCOMPARE(signalsSpy.count(), signalsSpySfpm.count());
        QVERIFY(indexesTester.compare());
    }
    
    void sourceModelResetTest()
    {
        QQmlEngine engine;

        auto source = R"([
            { "name": "A", "subname": "a1" },
            { "name": "A", "subname": "a2" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "C", "subname": "c2" },
            { "name": "C", "subname": "c3" }
        ])";

        ListModelWrapper sourceModel(engine, source);

        QSortFilterProxyModel sfpm;
        sfpm.setSourceModel(sourceModel);

        MovableModel model;
        model.setSourceModel(&sfpm);

        ModelSignalsSpy signalsSpy(&model);
        ModelSignalsSpy signalsSpySfpm(&sfpm);

        PersistentIndexesTester indexesTester(&model);

        sfpm.setSortRole(1);
        sfpm.sort(0, Qt::DescendingOrder);

        model.move(0, 1);

        auto source2 = R"([
            { "name": "E", "subname": "a1" },
            { "name": "F", "subname": "a2" },
            { "name": "F", "subname": "b1" },
            { "name": "G", "subname": "c1" },
            { "name": "H", "subname": "c2" },
            { "name": "H", "subname": "c3" }
        ])";

        ListModelWrapper sourceModel2(engine, source2);
        sfpm.setSourceModel(sourceModel2);
        sfpm.setFilterRole(0);
        sfpm.setFilterFixedString("H");

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(signalsSpy.modelResetSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(1), 2);
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(2), 5);
        QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 1);
    }

    void reorderingWhileSourceIsChangingTest_data()
    {
        QTest::addColumn<bool>("synced");

        QTest::newRow("synced") << true;
        QTest::newRow("desynced") << false;
    }

    void reorderingWhileSourceIsChangingTest()
    {
        QFETCH(bool, synced);

        QQmlEngine engine;
        ListModelWrapper source(engine, R"([
            { "name": "A" }, { "name": "B" }, { "name": "C" }
        ])");

        MovableModel model;
        model.setSourceModel(source);

        if (!synced)
            model.desyncOrder();

        const auto reorder = [&model, synced] {
            const auto method = synced ? "move" : "syncOrder";
            QTest::ignoreMessage(QtWarningMsg, QRegularExpression(
                    QStringLiteral("MovableModel: %1\\(\\) cannot be called .*").arg(method)));

            if (synced)
                model.move(0, 1);
            else
                model.syncOrder();
        };

        const auto names = [&model] {
            const auto nameRole = model.roleNames().key("name");
            QString names;
            for (int i = 0; i < model.rowCount(); i++)
                names += model.index(i, 0).data(nameRole).toString();
            return names;
        };

        const auto sourceModel = source.model();
        connect(sourceModel, &QAbstractItemModel::rowsAboutToBeInserted, &model, reorder);
        connect(sourceModel, &QAbstractItemModel::rowsAboutToBeRemoved, &model, reorder);
        connect(sourceModel, &QAbstractItemModel::rowsAboutToBeMoved, &model, reorder);

        source.append(QJsonArray { QJsonObject {{ "name", "D" }}});
        QCOMPARE(names(), "ABCD");

        source.remove(0);
        QCOMPARE(names(), "BCD");

        source.move(0, 2);
        QCOMPARE(names(), synced ? "CDB" : "BCD");
        QCOMPARE(model.synced(), synced);

        // allowed again
        model.syncOrder();
        model.move(0, 1);
        QCOMPARE(names(), "DCB");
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

        MovableModel model;
        model.setSourceModel(&sorted);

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
    void nestedRowsTest_data()
    {
        QTest::addColumn<bool>("synced");

        QTest::newRow("synced") << true;
        QTest::newRow("desynced") << false;
    }

    void nestedRowsTest()
    {
        QFETCH(bool, synced);

        TreeModel source({ "A", "B", "C" });

        MovableModel model;
        model.setSourceModel(&source);

        if (!synced)
            model.move(0, 1);

        const auto names = [&model] {
            QStringList names;
            for (int i = 0; i < model.rowCount(); i++)
                names << model.index(i, 0).data(Qt::UserRole).toString();
            return names.join("");
        };

        QAbstractItemModelTester tester(&model);
        ModelSignalsSpy signalsSpy(&model);

        // changes within the nested level
        const auto parent = [&source] { return source.index(0, 0); };

        for (int i = 0; i < 6; i++)
            source.insert(QString::number(i), i, parent());

        source.rename("x", source.index(1, 0, parent()));
        source.rename("y", source.index(5, 0, parent()));
        QVERIFY(source.move(0, parent(), 3, parent()));
        source.remove(1, parent());

        QCOMPARE(signalsSpy.count(), 0);
        QCOMPARE(names(), synced ? "ABC" : "BAC");

        // changes of the top level are still handled
        source.insert("D", 3);
        source.rename("E", source.index(1, 0));
        source.remove(0);

        QCOMPARE(names(), "ECD");
        QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 1);
        QCOMPARE(signalsSpy.dataChangedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 1);
    }

    void movingRowsBetweenLevelsTest_data()
    {
        nestedRowsTest_data();
    }

    // Not supported, content may be outdated until the source is reset
    void movingRowsBetweenLevelsTest()
    {
        QFETCH(bool, synced);

        TreeModel source({ "A", "B", "C" });
        source.insert("D", 0, source.index(0, 0));
        source.insert("E", 1, source.index(0, 0));

        MovableModel model;
        model.setSourceModel(&source);

        if (!synced)
            model.move(0, 1);

        const auto names = [&model] {
            QStringList names;
            for (int i = 0; i < model.rowCount(); i++)
                names << model.index(i, 0).data(Qt::UserRole).toString();
            return names.join("");
        };

        ModelSignalsSpy signalsSpy(&model);

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(
                                 "MovableModel: moving rows between the top level .*"));
        QVERIFY(source.move(0, source.index(0, 0), 3, {}));

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(
                                 "MovableModel: moving rows between the top level .*"));
        QVERIFY(source.move(0, source.index(0, 0), 4, {}));

        QCOMPARE(signalsSpy.count(), 0);

        // no crash on further changes
        source.insert("F", 5);
        names();
        source.remove(5);
        names();

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(
                                 "MovableModel: moving rows between the top level .*"));
        QVERIFY(source.move(0, {}, 0, source.index(1, 0)));
        names();

        source.reset();
        QCOMPARE(names(), "BCDE");
    }

    void rowsHaveNoChildrenTest()
    {
        TreeModel source({ "A", "A", "B" });
        source.insert("nested", 0, source.index(0, 0));

        MovableModel model;
        model.setSourceModel(&source);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.rowCount(model.index(0, 0)), 0);

        model.desyncOrder();
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.rowCount(model.index(0, 0)), 0);
    }
};

QTEST_MAIN(TestMovableModel)
#include "tst_MovableModel.moc"
