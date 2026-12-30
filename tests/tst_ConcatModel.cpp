#include <QAbstractItemModelTester>
#include <QIdentityProxyModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QSortFilterProxyModel>
#include <QStringListModel>
#include <QTest>

#include <functional>
#include <memory>
#include <set>

#include <qtmodelstoolkit/concatmodel.h>
#include <qtmodelstoolkit/testing/listmodelwrapper.h>
#include <qtmodelstoolkit/testing/modelsignalsspy.h>
#include <qtmodelstoolkit/testing/persistentindexestester.h>
#include <qtmodelstoolkit/testing/testmodel.h>
#include <qtmodelstoolkit/testing/treemodel.h>

#include <qqmlsortfilterproxymodel.h>
#include <filters/valuefilter.h>

using namespace qtmt;

namespace {
// Workaround for https://bugreports.qt.io/browse/QTBUG-57971 (ListModel doesn't
// emit modelReset when role names are initially set, therefore QIdentityProxyModel
// doesn't update role names appropriately)
class IdentityModel : public QIdentityProxyModel {
public:
    QHash<int,QByteArray>  roleNames() const override {
        if (sourceModel())
            return sourceModel()->roleNames();
        return {};
    }
};

// Changes its row count within layoutAboutToBeChanged/layoutChanged, like
// QSortFilterProxyModel::invalidate() does.
class LayoutChangingModel : public QAbstractListModel {
public:
    int rowCount(const QModelIndex& parent = {}) const override {
        return parent.isValid() ? 0 : m_names.size();
    }

    QVariant data(const QModelIndex& index, int role) const override {
        if (!index.isValid() || role != Qt::UserRole)
            return {};
        return m_names.at(index.row());
    }

    QHash<int, QByteArray> roleNames() const override {
        return {{ Qt::UserRole, "name" }};
    }

    void setNames(const QStringList& names) {
        emit layoutAboutToBeChanged();

        const auto persistentIndexes = persistentIndexList();
        const auto previousNames = m_names;
        m_names = names;

        for (const QModelIndex& idx : persistentIndexes)
            changePersistentIndex(
                        idx, index(m_names.indexOf(previousNames.at(idx.row()))));

        emit layoutChanged();
    }

private:
    QStringList m_names;
};

// Has no roles and no rows until both appear within
// layoutAboutToBeChanged/layoutChanged, with no insertion or reset.
class LateRolesModel : public QAbstractListModel {
public:
    explicit LateRolesModel(int nameRole) : m_nameRole(nameRole) {}

    int rowCount(const QModelIndex& parent = {}) const override {
        return parent.isValid() ? 0 : m_names.size();
    }

    QVariant data(const QModelIndex& index, int role) const override {
        if (!index.isValid() || m_names.isEmpty() || role != m_nameRole)
            return {};
        return m_names.at(index.row());
    }

    QHash<int, QByteArray> roleNames() const override {
        if (m_names.isEmpty())
            return {};
        return {{ m_nameRole, "name" }};
    }

    void setNames(const QStringList& names) {
        emit layoutAboutToBeChanged();
        m_names = names;
        emit layoutChanged();
    }

private:
    int m_nameRole;
    QStringList m_names;
};

} // unnamed namespace

class TestConcatModel: public QObject
{
    Q_OBJECT

    int roleForName(const QHash<int, QByteArray>& roles, const QByteArray& name) const
    {
        auto keys = roles.keys(name);

        if (keys.empty())
            return -1;

        return keys.first();
    }

private slots:
    void initializationTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "balance", 11 }, { "name", "n1" }},
            QJsonObject {{ "key", 2},{ "balance", 12 }, { "name", "n2" }},
            QJsonObject {{ "key", 3},{ "balance", 13}, { "name", "n3" }},
        });

        ListModelWrapper sourceModel2(engine, QJsonArray {});

        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "balance", 14 }, { "name", "n4" }, { "color", "red"}},
            QJsonObject {{ "balance", 15 }, { "name", "n5" }, { "color", "green"}},
            QJsonObject {{ "balance", 16 }, { "name", "n6" }, { "color", "blue"}},
            QJsonObject {{ "balance", 17 }, { "name", "n7" }, { "color", "pink"}},
        });

        ListModelWrapper sourceModel4(engine, QJsonArray {});

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1;
        source1.setModel(sourceModel1);

        SourceModel source2;
        source2.setModel(sourceModel2);

        SourceModel source3;
        source3.setModel(sourceModel3);

        SourceModel source4;
        source4.setModel(sourceModel4);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);
        sources.append(&sources, &source4);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        QCOMPARE(model.rowCount(), 7);
        QCOMPARE(roles.size(), 5);

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 3);
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), {});
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "key")), {});
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "key")), {});
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "key")), {});

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "balance")), 11);
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "balance")), 12);
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "balance")), 13);
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "balance")), 14);
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "balance")), 15);
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "balance")), 16);
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "balance")), 17);

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "name")), "n1");
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "name")), "n2");
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "name")), "n3");
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "name")), "n4");
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "name")), "n5");
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "name")), "n6");
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "name")), "n7");

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), {});
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), {});
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "color")), {});
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "color")), "red");
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "color")), "green");
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "color")), "blue");
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "color")), "pink");

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "whichModel")), {});

        // out of bounds
        QCOMPARE(model.index(-1, 0).isValid(), false);
        QCOMPARE(model.index(7, 0).isValid(), false);

        auto roleKeys = roles.keys();
        auto roleOutOfRange = *std::max_element(roleKeys.begin(),
                                                roleKeys.end()) + 1;
        QCOMPARE(model.data(model.index(0, 0), roleOutOfRange), {});

        // getting source model and source model row
        QCOMPARE(model.sourceModel(0), sourceModel1);
        QCOMPARE(model.sourceModel(1), sourceModel1);
        QCOMPARE(model.sourceModel(2), sourceModel1);
        QCOMPARE(model.sourceModel(3), sourceModel3);
        QCOMPARE(model.sourceModel(4), sourceModel3);
        QCOMPARE(model.sourceModel(5), sourceModel3);
        QCOMPARE(model.sourceModel(6), sourceModel3);
        QCOMPARE(model.sourceModel(7), nullptr);
        QCOMPARE(model.sourceModel(-1), nullptr);

        QCOMPARE(model.sourceModelRow(0), 0);
        QCOMPARE(model.sourceModelRow(1), 1);
        QCOMPARE(model.sourceModelRow(2), 2);
        QCOMPARE(model.sourceModelRow(3), 0);
        QCOMPARE(model.sourceModelRow(4), 1);
        QCOMPARE(model.sourceModelRow(5), 2);
        QCOMPARE(model.sourceModelRow(6), 3);
        QCOMPARE(model.sourceModelRow(7), -1);
        QCOMPARE(model.sourceModelRow(-1), -1);

        // getting row by source model source model row
        QCOMPARE(model.fromSourceRow(nullptr, 0), -1);

        QCOMPARE(model.fromSourceRow(sourceModel1, 0), 0);
        QCOMPARE(model.fromSourceRow(sourceModel1, 1), 1);
        QCOMPARE(model.fromSourceRow(sourceModel1, 2), 2);
        QCOMPARE(model.fromSourceRow(sourceModel1, 3), -1);
        QCOMPARE(model.fromSourceRow(sourceModel1, -1), -1);
        QCOMPARE(model.fromSourceRow(sourceModel2, 0), -1);
        QCOMPARE(model.fromSourceRow(sourceModel3, 0), 3);
        QCOMPARE(model.fromSourceRow(sourceModel3, 1), 4);
        QCOMPARE(model.fromSourceRow(sourceModel3, 2), 5);
        QCOMPARE(model.fromSourceRow(sourceModel3, 3), 6);
        QCOMPARE(model.fromSourceRow(sourceModel3, 4), -1);
    }

    void rowsMappingBeforeInitializationTest()
    {
        TestModel sourceModel(QList<QString>{ "name" });

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source;
        source.setModel(&sourceModel);
        sources.append(&sources, &source);

        auto verifyNoMapping = [&] {
            QCOMPARE(model.sourceModelRow(0), -1);
            QCOMPARE(model.sourceModel(0), nullptr);
            QCOMPARE(model.fromSourceRow(&sourceModel, 0), -1);
        };

        // before completion, both for empty and non-empty source model
        verifyNoMapping();
        sourceModel.append({ "A" });
        verifyNoMapping();
        sourceModel.remove(0);

        model.componentComplete();
        verifyNoMapping();

        sourceModel.append({ "A" });

        QCOMPARE(model.sourceModelRow(0), 0);
        QCOMPARE(model.sourceModel(0), &sourceModel);
        QCOMPARE(model.fromSourceRow(&sourceModel, 0), 0);
    }

    void settingPropagateResetTest()
    {
        ConcatModel model;
        QSignalSpy spy(&model, &ConcatModel::propagateResetsChanged);

        QCOMPARE(model.propagateResets(), false);
        model.setPropagateResets(false);
        QCOMPARE(spy.count(), 0);

        model.setPropagateResets(true);
        QCOMPARE(spy.count(), 1);
        model.setPropagateResets(true);
        QCOMPARE(spy.count(), 1);

        model.setPropagateResets(false);
        QCOMPARE(spy.count(), 2);
    }

    void dataChangeTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "balance", 11 }, { "name", "n1" }},
            QJsonObject {{ "key", 2},{ "balance", 12 }, { "name", "n2" }},
            QJsonObject {{ "key", 3},{ "balance", 13}, { "name", "n3" }},
        });

        ListModelWrapper sourceModel2(engine, QJsonArray {});

        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "balance", 14 }, { "name", "n4" }, { "color", "red"}},
            QJsonObject {{ "balance", 15 }, { "name", "n5" }, { "color", "green"}},
            QJsonObject {{ "balance", 16 }, { "name", "n6" }, { "color", "blue"}},
            QJsonObject {{ "balance", 17 }, { "name", "n7" }, { "color", "pink"}},
        });

        ListModelWrapper sourceModel4(engine, QJsonArray {});

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1;
        source1.setModel(sourceModel1);

        SourceModel source2;
        source2.setModel(sourceModel2);

        SourceModel source3;
        source3.setModel(sourceModel3);

        SourceModel source4;
        source4.setModel(sourceModel4);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);
        sources.append(&sources, &source4);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        // first non-empty source model modifications
        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel1.setProperty(0, "key", 21);
            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(0, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(0, 0));
            QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                     { roleForName(roles, "key") });

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 21);
        }
        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel1.setProperty(1, "balance", 22);
            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(1, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(1, 0));
            QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                     { roleForName(roles, "balance") });

            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "balance")), 22);
        }
        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel1.setProperty(2, "name", "n13");
            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(2, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(2, 0));
            QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                     { roleForName(roles, "name") });

            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "name")), "n13");
        }

        // second non-empty source model modifications
        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel3.setProperty(0, "balance", 24);
            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(3, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(3, 0));
            QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                     { roleForName(roles, "balance") });

            QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "balance")), 24);
        }
        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel3.setProperty(1, "name", "n25");
            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(4, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(4, 0));
            QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                     { roleForName(roles, "name") });

            QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "name")), "n25");
        }
        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel3.setProperty(2, "color", "orange");
            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(5, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(5, 0));
            QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                     { roleForName(roles, "color") });

            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "color")), "orange");
        }

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 21);
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 3);
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), {});
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "key")), {});
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "key")), {});
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "key")), {});

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "balance")), 11);
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "balance")), 22);
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "balance")), 13);
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "balance")), 24);
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "balance")), 15);
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "balance")), 16);
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "balance")), 17);

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "name")), "n1");
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "name")), "n2");
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "name")), "n13");
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "name")), "n4");
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "name")), "n25");
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "name")), "n6");
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "name")), "n7");

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), {});
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), {});
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "color")), {});
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "color")), "red");
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "color")), "green");
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "color")), "orange");
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "color")), "pink");

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "whichModel")), {});
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "whichModel")), {});
    }

    void dataChangeOnNotTrackedRoleTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "balance", 11 }, { "name", "n1" }},
            QJsonObject {{ "key", 2},{ "balance", 12 }, { "name", "n2" }},
            QJsonObject {{ "key", 3},{ "balance", 13}, { "name", "n3" }},
        });

        ListModelWrapper sourceModel2(engine, QJsonArray {});

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(sourceModel1);
        source2.setModel(sourceModel2);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        QCOMPARE(model.rowCount(), 3);

        sourceModel2.append(QJsonArray {
            QJsonObject {{ "someRole", 1}}, QJsonObject {{ "someRole", 2}},
            QJsonObject {{ "someRole", 3}}, QJsonObject {{ "someRole", 4}}
        });

        QCOMPARE(model.rowCount(), 7);

        QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
        sourceModel2.setProperty(0, "someRole", 42);
        QCOMPARE(dataChangedSpy.count(), 0);
    }

    void dataChangeWithEmptyRolesTest()
    {
        TestModel sourceModel1({{ "name", { "A", "B" }}});
        TestModel sourceModel2({{ "name", { "C", "D", "E" }}});

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&sourceModel1);
        source2.setModel(&sourceModel2);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);

        // empty list of roles means that all roles may have changed
        emit sourceModel2.dataChanged(sourceModel2.index(1, 0),
                                      sourceModel2.index(2, 0));

        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(dataChangedSpy.at(0).at(0).toModelIndex(), model.index(3, 0));
        QCOMPARE(dataChangedSpy.at(0).at(1).toModelIndex(), model.index(4, 0));
        QVERIFY(dataChangedSpy.at(0).at(2).value<QVector<int>>().isEmpty());

        // not empty list, but none of the roles is exposed
        emit sourceModel2.dataChanged(sourceModel2.index(1, 0),
                                      sourceModel2.index(2, 0), { 12345 });
        QCOMPARE(dataChangedSpy.count(), 1);
    }

    void dataChangeWithEmptyRolesBeforeInitializationTest()
    {
        TestModel sourceModel(QList<QString>{ "name" });

        // connected before the concat model, so the change is notified when the
        // inserted row is not known to the concat model yet
        connect(&sourceModel, &QAbstractItemModel::rowsInserted, this,
                [&sourceModel](const QModelIndex&, int first, int last) {
            emit sourceModel.dataChanged(sourceModel.index(first, 0),
                                         sourceModel.index(last, 0));
        });

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source;
        source.setModel(&sourceModel);
        sources.append(&sources, &source);

        model.componentComplete();

        QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
        sourceModel.append({ "A" });

        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(dataChangedSpy.count(), 0);
    }

    void dataInsertionTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "balance", 11 }, { "name", "n1" }},
            QJsonObject {{ "key", 2},{ "balance", 12 }, { "name", "n2" }},
            QJsonObject {{ "key", 3},{ "balance", 13}, { "name", "n3" }},
        });

        ListModelWrapper sourceModel2(engine, QJsonArray {});

        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "balance", 14 }, { "name", "n4" }, { "color", "red"}},
            QJsonObject {{ "balance", 15 }, { "name", "n5" }, { "color", "green"}},
            QJsonObject {{ "balance", 16 }, { "name", "n6" }, { "color", "blue"}},
            QJsonObject {{ "balance", 17 }, { "name", "n7" }, { "color", "pink"}},
        });

        ListModelWrapper sourceModel4(engine, QJsonArray {});

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1;
        source1.setModel(sourceModel1);

        SourceModel source2;
        source2.setModel(sourceModel2);

        SourceModel source3;
        source3.setModel(sourceModel3);

        SourceModel source4;
        source4.setModel(sourceModel4);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);
        sources.append(&sources, &source4);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        // inserting into first model
        {
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            sourceModel1.insert(0, QJsonObject {
                { "key", 200}, { "balance", 300 }, { "name", "n200" }
            });

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 0);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 0);

            QCOMPARE(model.rowCount(), 8);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 200);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "balance")), 300);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "name")), "n200");
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), {});
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "whichModel")), {});
        }
        {
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            sourceModel1.insert(2, QJsonObject {{ "key", 201}, { "balance", 301 }, { "name", "n201" }});

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 2);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 2);

            QCOMPARE(model.rowCount(), 9);

            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 201);
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "balance")), 301);
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "name")), "n201");
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "color")), {});
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "whichModel")), {});
        }

        // inserting into second, empty model
        {
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            sourceModel2.insert(0, QJsonObject {{ "key", 202}, { "balance", 302 }, { "name", "n202" }});

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 5);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 5);

            QCOMPARE(model.rowCount(), 10);

            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "key")), 202);
            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "balance")), 302);
            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "name")), "n202");
            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "color")), {});
            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "whichModel")), {});
        }

        // inserting into third
        {
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            sourceModel3.insert(2, QJsonObject {
                { "balance", 303 }, { "name", "n203" }, { "color", "brown" }
            });

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 8);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 8);

            QCOMPARE(model.rowCount(), 11);

            QCOMPARE(model.data(model.index(8, 0), roleForName(roles, "key")), {});
            QCOMPARE(model.data(model.index(8, 0), roleForName(roles, "balance")), 303);
            QCOMPARE(model.data(model.index(8, 0), roleForName(roles, "name")), "n203");
            QCOMPARE(model.data(model.index(8, 0), roleForName(roles, "color")), "brown");
            QCOMPARE(model.data(model.index(8, 0), roleForName(roles, "whichModel")), {});
        }

        // inserting into forth, empty model
        {
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            sourceModel4.insert(0, QJsonObject {
                { "key", 204 }, { "balance", 304 }, { "name", "n204" }, { "color", "black" }
            });

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 11);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 11);

            QCOMPARE(model.rowCount(), 12);

            QCOMPARE(model.data(model.index(11, 0), roleForName(roles, "key")), 204);
            QCOMPARE(model.data(model.index(11, 0), roleForName(roles, "balance")), 304);
            QCOMPARE(model.data(model.index(11, 0), roleForName(roles, "name")), "n204");
            QCOMPARE(model.data(model.index(11, 0), roleForName(roles, "color")), "black");
            QCOMPARE(model.data(model.index(11, 0), roleForName(roles, "whichModel")), {});
        }

        // inserting multiple items (first model)
        {
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            sourceModel1.append(QJsonArray {
                QJsonObject {{ "key", 205}, { "balance", 305 }, { "name", "n205" }},
                QJsonObject {{ "key", 206},{ "balance", 306 }, { "name", "n206" }}
            });

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 5);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 6);

            QCOMPARE(model.rowCount(), 14);

            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "key")), 205);
            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "balance")), 305);
            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "name")), "n205");
            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "color")), {});
            QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "whichModel")), {});

            QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "key")), 206);
            QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "balance")), 306);
            QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "name")), "n206");
            QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "color")), {});
            QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "whichModel")), {});
        }
    }

    void dataInsertionToEmptyModelTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine);
        ListModelWrapper sourceModel2(engine);

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1;
        source1.setModel(sourceModel1);

        SourceModel source2;
        source2.setModel(sourceModel2);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        QCOMPARE(model.roleNames(), {});

        {
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            sourceModel1.append(QJsonArray {
                QJsonObject {{ "key", 1}, { "balance", 11 }, { "name", "n1" }},
                QJsonObject {{ "key", 2},{ "balance", 12 }, { "name", "n2" }}
            });

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 0);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 1);

            QCOMPARE(model.rowCount(), 2);

            auto roles = model.roleNames();
            QCOMPARE(roles.size(), 4);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "balance")), 11);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "name")), "n1");
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "whichModel")), {});

            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "balance")), 12);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "name")), "n2");
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "whichModel")), {});
        }
        {
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            sourceModel2.append(QJsonArray {
                QJsonObject {{ "key", 3}, { "color", "red" }},
                QJsonObject {{ "key", 4}, { "color", "blue" }}
            });

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 2);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 3);

            QCOMPARE(model.rowCount(), 4);

            auto roles = model.roleNames();
            QCOMPARE(roles.size(), 4);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "balance")), 11);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "name")), "n1");
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "whichModel")), {});

            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "balance")), 12);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "name")), "n2");
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "whichModel")), {});

            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 3);
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "balance")), {});
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "name")), {});
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "whichModel")), {});

            QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 4);
            QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "balance")), {});
            QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "name")), {});
            QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "whichModel")), {});
        }
    }

    void deferredNonEmptyModelSettingTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });
        ListModelWrapper sourceModel2(engine, QJsonArray {
            QJsonObject {{ "key", 3}, { "color", "orange" }},
            QJsonObject {{ "key", 4}, { "color", "green" }}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});

        {
            QSignalSpy rowsAboutToBeInsertedSpy(
                        &model, &ConcatModel::rowsAboutToBeInserted);
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            // checking validity inside rowsAboutToBeInserted signal
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeInserted, &context,
                        [&model] { QCOMPARE(model.rowCount(), 0); });

                source1.setModel(sourceModel1);
            }

            QCOMPARE(rowsAboutToBeInsertedSpy.count(), 1);
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(1), 0);
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(2), 1);

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 0);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 1);

            QCOMPARE(model.roleNames().size(), 3);
            QCOMPARE(model.rowCount(), 2);

            // check if connections are established correctly
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel1.setProperty(1, "color", "white");

            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(1, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(1, 0));
        }
        {
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeInserted, &context,
                        [&model] { QCOMPARE(model.rowCount(), 2); });

                source2.setModel(sourceModel2);
            }

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 2);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 3);

            QCOMPARE(model.roleNames().size(), 3);
            QCOMPARE(model.rowCount(), 4);

            // check if connections are established correctly
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel2.setProperty(1, "color", "black");

            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(3, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(3, 0));
        }
    }

    void deferredEmptyModelSettingTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine);
        ListModelWrapper sourceModel2(engine);

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        source1.setModel(sourceModel1);
        source2.setModel(sourceModel2);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});

        {
            QSignalSpy rowsAboutToBeInsertedSpy(
                        &model, &ConcatModel::rowsAboutToBeInserted);
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            // checking validity inside rowsAboutToBeInserted signal
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeInserted, &context,
                        [&model] { QCOMPARE(model.rowCount(), 0); });

                sourceModel2.append(QJsonArray {
                    QJsonObject {{ "key", 1}, { "color", "red" }},
                    QJsonObject {{ "key", 2}, { "color", "blue" }}
                });
            }

            QCOMPARE(rowsAboutToBeInsertedSpy.count(), 1);
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(1), 0);
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(2), 1);

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 0);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 1);

            QCOMPARE(model.roleNames().size(), 3);
            QCOMPARE(model.rowCount(), 2);

            // check if connections are established correctly
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel2.setProperty(1, "color", "white");

            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(1, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(1, 0));
        }
        {
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeInserted, &context,
                        [&model] { QCOMPARE(model.rowCount(), 2); });

                sourceModel1.append(QJsonArray {
                    QJsonObject {{ "key", 3}, { "color", "green" }, { "value", 42}},
                    QJsonObject {{ "key", 4}, { "color", "white" }, { "value", 43}}
                });
            }

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 0);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 1);

            QCOMPARE(model.roleNames().size(), 3);
            QCOMPARE(model.rowCount(), 4);

            // check if connections are established correctly
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel2.setProperty(1, "color", "black");

            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(3, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(3, 0));
        }
    }

    void settingModelsWithDifferentRolesTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "color", "red" }, { "key", 1}},
            QJsonObject {{ "color", "blue" }, { "key", 2}}
        });
        ListModelWrapper sourceModel2(engine, QJsonArray {
            QJsonObject {{ "key", 3}},
            QJsonObject {{ "key", 4}}
        });
        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }, { "value", 42}},
            QJsonObject {{ "key", 2}, { "color", "blue" }, { "value", 42}}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        source1.setModel(sourceModel1);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.roleNames().count(), 3);

        {
            QSignalSpy rowsAboutToBeInsertedSpy(
                        &model, &ConcatModel::rowsAboutToBeInserted);
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            // checking validity inside rowsAboutToBeInserted signal
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeInserted, &context,
                        [&model] { QCOMPARE(model.rowCount(), 2); });

                source2.setModel(sourceModel2);
            }

            QCOMPARE(rowsAboutToBeInsertedSpy.count(), 1);
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(1), 2);
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(2), 3);

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 2);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 3);

            QCOMPARE(model.roleNames().size(), 3);
            QCOMPARE(model.rowCount(), 4);

            // check if connections are established correctly
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel1.setProperty(1, "color", "white");

            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(1, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(1, 0));
        }

        {
            QSignalSpy rowsAboutToBeInsertedSpy(
                        &model, &ConcatModel::rowsAboutToBeInserted);
            QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

            // checking validity inside rowsAboutToBeInserted signal
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeInserted, &context,
                        [&model] { QCOMPARE(model.rowCount(), 4); });

                source3.setModel(sourceModel3);
            }

            QCOMPARE(rowsAboutToBeInsertedSpy.count(), 1);
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(1), 4);
            QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(2), 5);

            QCOMPARE(rowsInsertedSpy.count(), 1);
            QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsInsertedSpy.at(0).at(1), 4);
            QCOMPARE(rowsInsertedSpy.at(0).at(2), 5);

            QCOMPARE(model.roleNames().size(), 3);
            QCOMPARE(model.rowCount(), 6);

            // check if connections are established correctly
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel3.setProperty(0, "color", "white");

            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(4, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(4, 0));
        }
    }

    void unsettingModelsTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });
        ListModelWrapper sourceModel2(engine, QJsonArray {
            QJsonObject {{ "key", 3}},
            QJsonObject {{ "key", 4}}
        });
        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "key", 5}, { "color", "red" }, { "value", 42}},
            QJsonObject {{ "key", 6}, { "color", "green" }, { "value", 43}}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        source1.setModel(sourceModel1);
        source2.setModel(sourceModel2);
        source3.setModel(sourceModel3);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        QCOMPARE(model.rowCount(), 6);
        QCOMPARE(model.roleNames().count(), 4);

        {
            QSignalSpy rowsAboutToBeRemovedSpy(&model, &ConcatModel::rowsAboutToBeRemoved);
            QSignalSpy rowsRemovedSpy(&model, &ConcatModel::rowsRemoved);

            // checking validity inside rowsAboutToBeRemoved signal
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeRemoved, &context,
                        [&model] { QCOMPARE(model.rowCount(), 6); });

                source1.setModel(nullptr);
            }

            QCOMPARE(model.rowCount(), 4);

            QCOMPARE(rowsAboutToBeRemovedSpy.count(), 1);
            QCOMPARE(rowsRemovedSpy.count(), 1);

            QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(1), 0);
            QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(2), 1);

            QCOMPARE(rowsRemovedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsRemovedSpy.at(0).at(1), 0);
            QCOMPARE(rowsRemovedSpy.at(0).at(2), 1);
        }
        {
            QSignalSpy rowsAboutToBeRemovedSpy(&model, &ConcatModel::rowsAboutToBeRemoved);
            QSignalSpy rowsRemovedSpy(&model, &ConcatModel::rowsRemoved);

            // checking validity inside rowsAboutToBeRemoved signal
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeRemoved, &context,
                        [&model] { QCOMPARE(model.rowCount(), 4); });

                source3.setModel(nullptr);
            }

            QCOMPARE(rowsAboutToBeRemovedSpy.count(), 1);
            QCOMPARE(rowsRemovedSpy.count(), 1);

            QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(1), 2);
            QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(2), 3);

            QCOMPARE(rowsRemovedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsRemovedSpy.at(0).at(1), 2);
            QCOMPARE(rowsRemovedSpy.at(0).at(2), 3);
        }
        {
            QSignalSpy rowsAboutToBeRemovedSpy(&model, &ConcatModel::rowsAboutToBeRemoved);
            QSignalSpy rowsRemovedSpy(&model, &ConcatModel::rowsRemoved);

            // checking validity inside rowsAboutToBeRemoved signal
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeRemoved, &context,
                        [&model] { QCOMPARE(model.rowCount(), 2); });

                source2.setModel(nullptr);
            }

            QCOMPARE(rowsAboutToBeRemovedSpy.count(), 1);
            QCOMPARE(rowsRemovedSpy.count(), 1);

            QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(1), 0);
            QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(2), 1);

            QCOMPARE(rowsRemovedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(rowsRemovedSpy.at(0).at(1), 0);
            QCOMPARE(rowsRemovedSpy.at(0).at(2), 1);
        }
        {
            QSignalSpy rowsAboutToBeRemovedSpy(&model, &ConcatModel::rowsAboutToBeRemoved);
            QSignalSpy rowsRemovedSpy(&model, &ConcatModel::rowsRemoved);

            source2.setModel(nullptr);

            QCOMPARE(rowsAboutToBeRemovedSpy.count(), 0);
            QCOMPARE(rowsRemovedSpy.count(), 0);
        }

        // check if signals are disconnected properly
        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            sourceModel1.setProperty(0, "key", 11);
            sourceModel2.setProperty(0, "key", 12);
            sourceModel3.setProperty(0, "key", 13);

            QCOMPARE(dataChangedSpy.count(), 0);
        }
    }

    void replacingModelsTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });
        ListModelWrapper sourceModel2(engine, QJsonArray {
            QJsonObject {{ "key", 3}},
            QJsonObject {{ "key", 4}}
        });
        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "key", 5}, { "color", "red" }, { "value", 42}},
            QJsonObject {{ "key", 6}, { "color", "green" }, { "value", 43}}
        });
        ListModelWrapper sourceModel4(engine, QJsonArray {
            QJsonObject {{ "color", "orange" }, { "value", 44}, { "key", 7}},
            QJsonObject {{ "color", "green" }, { "value", 45}, { "key", 8}},
            QJsonObject {{ "color", "brown" }, { "value", 46}, { "key", 9}}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        source1.setModel(sourceModel1);
        source2.setModel(sourceModel2);
        source3.setModel(sourceModel3);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        QCOMPARE(model.rowCount(), 6);
        QCOMPARE(model.roleNames().count(), 4);

        QSignalSpy rowsAboutToBeRemovedSpy(&model, &ConcatModel::rowsAboutToBeRemoved);
        QSignalSpy rowsRemovedSpy(&model, &ConcatModel::rowsRemoved);

        QSignalSpy rowsAboutToBeInsertedSpy(
                    &model, &ConcatModel::rowsAboutToBeInserted);
        QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

        // checking validity inside rowsAboutToBeRemoved signal
        {
            QObject context;
            connect(&model, &ConcatModel::rowsAboutToBeRemoved, &context,
                    [&model] { QCOMPARE(model.rowCount(), 6); });

            connect(&model, &ConcatModel::rowsRemoved, &context,
                    [&model] { QCOMPARE(model.rowCount(), 4); });

            connect(&model, &ConcatModel::rowsAboutToBeInserted, &context,
                    [&model] { QCOMPARE(model.rowCount(), 4); });

            source2.setModel(sourceModel4);
        }

        QCOMPARE(model.rowCount(), 7);

        QCOMPARE(rowsAboutToBeRemovedSpy.count(), 1);
        QCOMPARE(rowsRemovedSpy.count(), 1);

        QCOMPARE(rowsAboutToBeInsertedSpy.count(), 1);
        QCOMPARE(rowsInsertedSpy.count(), 1);

        QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(1), 2);
        QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(2), 3);

        QCOMPARE(rowsRemovedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(rowsRemovedSpy.at(0).at(1), 2);
        QCOMPARE(rowsRemovedSpy.at(0).at(2), 3);

        QCOMPARE(rowsAboutToBeInsertedSpy.count(), 1);
        QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(1), 2);
        QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(2), 4);

        QCOMPARE(rowsInsertedSpy.count(), 1);
        QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(rowsInsertedSpy.at(0).at(1), 2);
        QCOMPARE(rowsInsertedSpy.at(0).at(2), 4);

        // check if previous model is disconnected
        QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
        sourceModel2.setProperty(0, "key", 234);

        QCOMPARE(dataChangedSpy.count(), 0);

        // content validation
        auto roles = model.roleNames();

        QCOMPARE(roles.count(), 4);

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 7);
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 8);
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "key")), 9);
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "key")), 5);
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "key")), 6);

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "color")), "orange");
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "color")), "green");
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "color")), "brown");
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "color")), "red");
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "color")), "green");

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "value")), {});
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "value")), {});
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "value")), 44);
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "value")), 45);
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "value")), 46);
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "value")), 42);
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "value")), 43);
    }

    // Roles of the replacement have different ids than roles of the previous
    // model, rows are added later.
    void replacingModelWithEmptyOneTest_data()
    {
        QTest::addColumn<bool>("throughNull");

        QTest::newRow("directly") << false;
        QTest::newRow("through null") << true;
    }

    void replacingModelWithEmptyOneTest()
    {
        QFETCH(bool, throughNull);

        TestModel sourceModel1({
            { "name", { "A", "B" }},
            { "key", { "1", "2" }}
        });
        TestModel sourceModel2({
            { "name", { "C" }},
            { "key", { "3" }}
        });
        TestModel replacement(QList<QString>{ "key", "other", "name" });

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&sourceModel1);
        source2.setModel(&sourceModel2);
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        QAbstractItemModelTester tester(&model);
        auto roles = model.roleNames();

        if (throughNull)
            source2.setModel(nullptr);

        source2.setModel(&replacement);
        QCOMPARE(model.rowCount(), 2);

        replacement.append({ "4", "x", "D" });

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(2), roleForName(roles, "name")), "D");
        QCOMPARE(model.data(model.index(2), roleForName(roles, "key")), "4");

        QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
        replacement.update(0, 2, "E");

        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                 { roleForName(roles, "name") });
    }

    // Roles of the replacement are available after the first insertion
    void replacingModelWithEmptyOneWithoutRolesTest()
    {
        TestModel sourceModel1({
            { "name", { "A", "B" }},
            { "key", { "1", "2" }}
        });
        TestModel sourceModel2({
            { "name", { "C" }},
            { "key", { "3" }}
        });
        TestModel replacement;

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&sourceModel1);
        source2.setModel(&sourceModel2);
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        QAbstractItemModelTester tester(&model);
        auto roles = model.roleNames();

        source2.setModel(&replacement);
        replacement.appendAndInitRoles({{ "key", { "4" }}, { "name", { "D" }}});

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(2), roleForName(roles, "name")), "D");
        QCOMPARE(model.data(model.index(2), roleForName(roles, "key")), "4");
    }

    void replacingOneOfSharedSourceModelsTest_data()
    {
        QTest::addColumn<bool>("initialized");

        QTest::newRow("initialized") << true;
        QTest::newRow("not initialized") << false;
    }

    void replacingOneOfSharedSourceModelsTest()
    {
        QFETCH(bool, initialized);

        TestModel sourceModel1(QList<QString>{ "name" });
        TestModel sourceModel2(QList<QString>{ "name" });

        if (initialized)
            sourceModel1.append({ "A" });

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;
        source1.setModel(&sourceModel1);
        source2.setModel(&sourceModel1);
        source3.setModel(&sourceModel1);
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        model.componentComplete();

        QAbstractItemModelTester tester(&model);

        source1.setModel(&sourceModel2);
        source3.setModel(nullptr);

        if (!initialized)
            sourceModel1.append({ "A" });

        QCOMPARE(model.rowCount(), 1);

        ModelSignalsSpy signalsSpy(&model);

        sourceModel1.append({ "B" });
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 1);

        sourceModel1.update(0, 0, "C");
        QCOMPARE(signalsSpy.dataChangedSpy.count(), 1);

        sourceModel2.append({ "D" });
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 2);

        // the last one using that model
        source2.setModel(nullptr);
        QCOMPARE(model.rowCount(), 1);

        const auto signalsCount = signalsSpy.count();
        sourceModel1.append({ "E" });
        sourceModel1.update(0, 0, "F");
        QCOMPARE(signalsSpy.count(), signalsCount);

        // the same model set again
        source3.setModel(&sourceModel1);
        QCOMPARE(model.rowCount(), 4);

        sourceModel1.remove(0);
        QCOMPARE(model.rowCount(), 3);

        auto role = roleForName(model.roleNames(), "name");
        QCOMPARE(model.data(model.index(0), role), "D");
        QCOMPARE(model.data(model.index(1), role), "B");
        QCOMPARE(model.data(model.index(2), role), "E");
    }

    // Model of one of the sources is replaced by a consumer in response to the
    // signal caused by the model being replaced.
    void replacingSharedSourceModelWithinSignalTest()
    {
        TestModel sourceModel1({{ "name", { "A", "B" }}});
        TestModel sourceModel2({{ "name", { "C", "D" }}});

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&sourceModel1);
        source2.setModel(&sourceModel1);
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        QAbstractItemModelTester tester(&model);

        connect(&model, &ConcatModel::dataChanged, &source1,
                [&] { source1.setModel(&sourceModel2); });

        sourceModel1.update(0, 0, "E");
        sourceModel1.append({ "F" });

        QCOMPARE(model.rowCount(), 5);

        auto role = roleForName(model.roleNames(), "name");
        QCOMPARE(model.data(model.index(0), role), "C");
        QCOMPARE(model.data(model.index(2), role), "E");
        QCOMPARE(model.data(model.index(4), role), "F");
    }

    void deletingModelsTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });
        auto sourceModel2 = std::make_unique<ListModelWrapper>(engine, QJsonArray {
            QJsonObject {{ "key", 3}},
            QJsonObject {{ "key", 4}}
        });
        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "key", 5}, { "color", "red" }, { "value", 42}},
            QJsonObject {{ "key", 6}, { "color", "green" }, { "value", 43}}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        source1.setModel(sourceModel1);
        source2.setModel(*sourceModel2);
        source3.setModel(sourceModel3);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        QCOMPARE(model.rowCount(), 6);
        QCOMPARE(roles.count(), 4);

        QSignalSpy rowsAboutToBeRemovedSpy(&model, &ConcatModel::rowsAboutToBeRemoved);
        QSignalSpy rowsRemovedSpy(&model, &ConcatModel::rowsRemoved);

        QSignalSpy modelChangedSpy(&source2, &SourceModel::modelChanged);

        // checking validity inside rowsAboutToBeRemoved and rowsRemoved signals
        {
            QObject context;
            connect(&model, &ConcatModel::rowsAboutToBeRemoved, &context, [&] {
                QCOMPARE(model.rowCount(), 6);
                QCOMPARE(model.sourceModel(2), nullptr);
                QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), {});
            });
            connect(&model, &ConcatModel::rowsRemoved, &context,
                    [&model] { QCOMPARE(model.rowCount(), 4); });

            sourceModel2.reset();

            // rows are removed asynchronously
            QCOMPARE(source2.model(), nullptr);
            QCOMPARE(modelChangedSpy.count(), 0);
            QCOMPARE(model.rowCount(), 6);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), {});
            QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), {});
            QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "key")), 5);

            QCoreApplication::processEvents();
        }

        QCOMPARE(source2.model(), nullptr);
        QCOMPARE(modelChangedSpy.count(), 1);

        QCOMPARE(model.rowCount(), 4);

        QCOMPARE(rowsAboutToBeRemovedSpy.count(), 1);
        QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(1), 2);
        QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(2), 3);

        QCOMPARE(rowsRemovedSpy.count(), 1);
        QCOMPARE(rowsRemovedSpy.at(0).at(1), 2);
        QCOMPARE(rowsRemovedSpy.at(0).at(2), 3);

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 5);
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 6);

        source2.setModel(sourceModel1);

        QCOMPARE(model.rowCount(), 6);
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 1);
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 2);
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "key")), 5);
    }

    void deletingSharedSourceModelTest()
    {
        TestModel sourceModel1({{ "name", { "A", "B" }}});
        auto sourceModel2 = std::make_unique<TestModel>(
                    QList<QPair<QString, QVariantList>>{{ "name", { "C", "D" }}});

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;
        source1.setModel(sourceModel2.get());
        source2.setModel(&sourceModel1);
        source3.setModel(sourceModel2.get());
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        model.componentComplete();
        QCOMPARE(model.rowCount(), 6);

        QAbstractItemModelTester tester(&model);
        QPersistentModelIndex removed(model.index(1));
        QPersistentModelIndex remaining(model.index(2));
        QSignalSpy rowsRemovedSpy(&model, &ConcatModel::rowsRemoved);

        sourceModel2.reset();
        QCoreApplication::processEvents();

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(rowsRemovedSpy.count(), 2);
        QVERIFY(!removed.isValid());
        QCOMPARE(remaining.row(), 0);

        auto roles = model.roleNames();
        QCOMPARE(model.data(model.index(0), roleForName(roles, "name")), "A");
        QCOMPARE(model.data(model.index(1), roleForName(roles, "name")), "B");
    }

    // The proxy is notified about the deletion after the concat model, reading
    // from it must be safe while handling signals.
    void deletingSourceModelUsedAlsoViaProxyTest()
    {
        auto sourceModel = std::make_unique<TestModel>(
                    QList<QPair<QString, QVariantList>>{{ "name", { "A", "B" }}});

        SourceModel source1, source2;
        source1.setModel(sourceModel.get());

        IdentityModel proxy;
        proxy.setSourceModel(sourceModel.get());
        source2.setModel(&proxy);

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();
        QCOMPARE(model.rowCount(), 4);

        const auto role = roleForName(model.roleNames(), "name");
        auto readAll = [&] {
            for (auto i = 0; i < model.rowCount(); i++)
                model.data(model.index(i), role);
        };

        connect(&model, &ConcatModel::rowsAboutToBeRemoved, this, readAll);
        connect(&model, &ConcatModel::rowsRemoved, this, readAll);

        QSignalSpy rowsRemovedSpy(&model, &ConcatModel::rowsRemoved);

        sourceModel.reset();
        readAll();
        QCOMPARE(rowsRemovedSpy.count(), 0);

        QCoreApplication::processEvents();
        QCOMPARE(rowsRemovedSpy.count(), 1);
    }

    void replacingDeletedModelTest()
    {
        TestModel sourceModel1({{ "name", { "A", "B" }}});
        TestModel replacement(QList<QPair<QString, QVariantList>>{{ "name", { "E" }}});
        auto sourceModel2 = std::make_unique<TestModel>(
                    QList<QPair<QString, QVariantList>>{{ "name", { "C", "D" }}});

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&sourceModel1);
        source2.setModel(sourceModel2.get());
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        QAbstractItemModelTester tester(&model);
        ModelSignalsSpy signalsSpy(&model);

        // replaced before the notification about the deletion
        sourceModel2.reset();
        source2.setModel(&replacement);
        QCoreApplication::processEvents();

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 1);
        QCOMPARE(model.data(model.index(2),
                            roleForName(model.roleNames(), "name")), "E");
    }

    void deletingModelBeforeInitializationTest()
    {
        TestModel sourceModel1(QList<QString>{ "name" });
        auto sourceModel2 = std::make_unique<TestModel>(QList<QString>{ "name" });

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&sourceModel1);
        source2.setModel(sourceModel2.get());
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        QAbstractItemModelTester tester(&model);
        ModelSignalsSpy signalsSpy(&model);

        QSignalSpy modelChangedSpy(&source2, &SourceModel::modelChanged);

        sourceModel2.reset();
        QCOMPARE(modelChangedSpy.count(), 0); // notified asynchronously
        QCoreApplication::processEvents();
        QCOMPARE(modelChangedSpy.count(), 1);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(signalsSpy.count(), 0);

        sourceModel1.append({ "A" });

        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 1);
    }

    void removalTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });
        ListModelWrapper sourceModel2(engine, QJsonArray {
            QJsonObject {{ "key", 3}},
            QJsonObject {{ "key", 4}},
            QJsonObject {{ "key", 5}}
        });
        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "key", 6}, { "color", "red" }, { "value", 42}},
            QJsonObject {{ "key", 7}, { "color", "green" }, { "value", 43}}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        source1.setModel(sourceModel1);
        source2.setModel(sourceModel2);
        source3.setModel(sourceModel3);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        QCOMPARE(model.rowCount(), 7);
        QCOMPARE(roles.count(), 4);

        QSignalSpy rowsAboutToBeRemovedSpy(&model, &ConcatModel::rowsAboutToBeRemoved);
        QSignalSpy rowsRemovedSpy(&model, &ConcatModel::rowsRemoved);

        // checking validity inside rowsAboutToBeRemoved signal
        {
            QObject context;
            connect(&model, &ConcatModel::rowsAboutToBeRemoved, &context,
                    [this, &model, &roles] {
                QCOMPARE(model.rowCount(), 7);
                QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 4);
            });

            sourceModel2.remove(1, 2);
        }

        QCOMPARE(model.rowCount(), 5);

        QCOMPARE(rowsAboutToBeRemovedSpy.count(), 1);
        QCOMPARE(rowsRemovedSpy.count(), 1);

        QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(1), 3);
        QCOMPARE(rowsAboutToBeRemovedSpy.at(0).at(2), 4);

        QCOMPARE(rowsRemovedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(rowsRemovedSpy.at(0).at(1), 3);
        QCOMPARE(rowsRemovedSpy.at(0).at(2), 4);

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 3);
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 6);
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "key")), 7);
    }

    void moveTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });
        ListModelWrapper sourceModel2(engine, QJsonArray {
            QJsonObject {{ "key", 3}},
            QJsonObject {{ "key", 4}},
            QJsonObject {{ "key", 5}}
        });
        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "key", 6}, { "color", "red" }, { "value", 42}},
            QJsonObject {{ "key", 7}, { "color", "green" }, { "value", 43}}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        source1.setModel(sourceModel1);
        source2.setModel(sourceModel2);
        source3.setModel(sourceModel3);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        QCOMPARE(model.rowCount(), 7);
        QCOMPARE(roles.count(), 4);

        QSignalSpy rowsAboutToBeMovedSpy(&model, &ConcatModel::rowsAboutToBeMoved);
        QSignalSpy rowsMovedSpy(&model, &ConcatModel::rowsMoved);

        // checking validity inside rowsAboutToBeRemoved signal
        {
            QObject context;
            connect(&model, &ConcatModel::rowsAboutToBeMoved, &context,
                    [this, &model, &roles] {
                QCOMPARE(model.rowCount(), 7);
                QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 4);
            });

            sourceModel2.move(1, 0, 2);
        }

        QCOMPARE(model.rowCount(), 7);

        QCOMPARE(rowsAboutToBeMovedSpy.count(), 1);
        QCOMPARE(rowsMovedSpy.count(), 1);

        QCOMPARE(rowsAboutToBeMovedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(rowsAboutToBeMovedSpy.at(0).at(1), 3);
        QCOMPARE(rowsAboutToBeMovedSpy.at(0).at(2), 4);
        QCOMPARE(rowsAboutToBeMovedSpy.at(0).at(3), QModelIndex{});
        QCOMPARE(rowsAboutToBeMovedSpy.at(0).at(4), 2);

        QCOMPARE(rowsMovedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(rowsMovedSpy.at(0).at(1), 3);
        QCOMPARE(rowsMovedSpy.at(0).at(2), 4);
        QCOMPARE(rowsMovedSpy.at(0).at(3), QModelIndex{});
        QCOMPARE(rowsMovedSpy.at(0).at(4), 2);
    }

    void layoutChangedTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });
        ListModelWrapper sourceModel2(engine, QJsonArray {
            QJsonObject {{ "key", 3}},
            QJsonObject {{ "key", 4}},
            QJsonObject {{ "key", 5}}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        source1.setModel(sourceModel1);
        source2.setModel(sourceModel2);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        QCOMPARE(model.rowCount(), 5);
        QCOMPARE(roles.count(), 3);

        // register types to avoid warnings regarding signal params
        qRegisterMetaType<QList<QPersistentModelIndex>>();
        qRegisterMetaType<QAbstractItemModel::LayoutChangeHint>();

        QSignalSpy layoutAboutToBeChangedSpy(&model, &ConcatModel::layoutAboutToBeChanged);
        QSignalSpy layoutChangedSpy(&model, &ConcatModel::layoutChanged);

        emit sourceModel1.model()->layoutAboutToBeChanged();
        QCOMPARE(layoutAboutToBeChangedSpy.count(), 1);
        QCOMPARE(layoutChangedSpy.count(), 0);

        emit sourceModel1.model()->layoutChanged();
        QCOMPARE(layoutAboutToBeChangedSpy.count(), 1);
        QCOMPARE(layoutChangedSpy.count(), 1);
    }

    void modelResetWhenEmptyTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine);
        ListModelWrapper sourceModel2(engine);
        ListModelWrapper sourceModel3(engine);
        ListModelWrapper sourceModel4(engine);
        ListModelWrapper sourceModel5(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        IdentityModel proxy1, proxy2, proxy3;

        proxy1.setSourceModel(sourceModel1);
        proxy2.setSourceModel(sourceModel2);
        proxy3.setSourceModel(sourceModel3);

        source1.setModel(&proxy1);
        source2.setModel(&proxy2);
        source3.setModel(&proxy3);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});

        {
            ModelSignalsSpy signalsSpy(&model);
            proxy2.setSourceModel(sourceModel4);

            QCOMPARE(signalsSpy.count(), 0);
            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});
        }
        {
            ModelSignalsSpy signalsSpy(&model);

            // checking validity inside rowsAboutToBeInserted signal
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeInserted, &context,
                        [&model] { QCOMPARE(model.rowCount(), 0); });

                proxy2.setSourceModel(sourceModel5);
            }

            QCOMPARE(signalsSpy.count(), 2);

            QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.count(), 1);
            QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.at(0).at(1), 0);
            QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.at(0).at(2), 1);

            QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 1);
            QCOMPARE(signalsSpy.rowsInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(signalsSpy.rowsInsertedSpy.at(0).at(1), 0);
            QCOMPARE(signalsSpy.rowsInsertedSpy.at(0).at(2), 1);

            auto roles = model.roleNames();

            QCOMPARE(model.rowCount(), 2);
            QCOMPARE(roles.count(), 3);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");
        }
    }

    void modelResetWhenEmptyWithPropagateResetsTest()
    {
        QQmlEngine engine;
        ConcatModel model;
        model.setPropagateResets(true);

        ListModelWrapper sourceModel1(engine);
        ListModelWrapper sourceModel2(engine);
        ListModelWrapper sourceModel3(engine);
        ListModelWrapper sourceModel4(engine);
        ListModelWrapper sourceModel5(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        IdentityModel proxy1, proxy2, proxy3;

        proxy1.setSourceModel(sourceModel1);
        proxy2.setSourceModel(sourceModel2);
        proxy3.setSourceModel(sourceModel3);

        source1.setModel(&proxy1);
        source2.setModel(&proxy2);
        source3.setModel(&proxy3);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});

        {
            ModelSignalsSpy signalsSpy(&model);
            proxy2.setSourceModel(sourceModel4);

            QCOMPARE(signalsSpy.count(), 0);
            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});
        }
        {
            ModelSignalsSpy signalsSpy(&model);

            // checking validity inside rowsAboutToBeInserted signal
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeInserted, &context,
                        [&model] { QCOMPARE(model.rowCount(), 0); });

                proxy2.setSourceModel(sourceModel5);
            }

            QCOMPARE(signalsSpy.count(), 2);

            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 1);

            auto roles = model.roleNames();

            QCOMPARE(model.rowCount(), 2);
            QCOMPARE(roles.count(), 3);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");
        }
    }

    void modelResetWhenNotEmptyTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });
        ListModelWrapper sourceModel2(engine, QJsonArray {
            QJsonObject {{ "key", 3}},
            QJsonObject {{ "key", 4}},
            QJsonObject {{ "key", 5}}
        });
        ListModelWrapper sourceModel3(engine);

        ListModelWrapper sourceModel4(engine);
        ListModelWrapper sourceModel5(engine, QJsonArray {
            QJsonObject {{ "color", "red" }, { "name", "a" }, { "key", 11}},
            QJsonObject {{ "color", "blue" }, { "name", "b" }, { "key", 12}},
            QJsonObject {{ "color", "pink" }, { "name", "c" }, { "key", 13}}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        IdentityModel proxy1, proxy2, proxy3;

        proxy1.setSourceModel(sourceModel1);
        proxy2.setSourceModel(sourceModel2);
        proxy3.setSourceModel(sourceModel3);

        source1.setModel(&proxy1);
        source2.setModel(&proxy2);
        source3.setModel(&proxy3);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        QCOMPARE(model.rowCount(), 5);
        QCOMPARE(roles.count(), 3);

        // reset to empty model
        {
            ModelSignalsSpy signalsSpy(&model);

            // checking validity inside rowsAboutToBeRemoved signal
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeRemoved, &context,
                        [this, &model, &roles] {
                    QCOMPARE(model.rowCount(), 5);

                    QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 4);
                    QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "color")), {});
                });

                proxy2.setSourceModel(sourceModel4);
            }

            QCOMPARE(signalsSpy.count(), 2);

            QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.count(), 1);
            QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 1);
            QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(1), 2);
            QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(2), 4);

            QCOMPARE(model.rowCount(), 2);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");

            // insert some data to check if roles are re-initialized properly
            sourceModel4.append(QJsonArray {
                QJsonObject {{ "color", "purple"}, { "key", 3} },
                QJsonObject {{ "color", "green" }, { "key", 4}}
            });

            QCOMPARE(model.rowCount(), 4);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 3);
            QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 4);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "color")), "purple");
            QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "color")), "green");

            sourceModel4.clear();
        }
        // reset to not empty model
        {
            ModelSignalsSpy signalsSpy(&model);

            // checking validity inside rowsAboutToBeRemoved, rowsRemoved and
            // rowsAboutToBeInserted signals
            {
                QObject context;
                connect(&model, &ConcatModel::rowsAboutToBeRemoved, &context,
                        [this, &model, &roles] {
                    QCOMPARE(model.rowCount(), 2);

                    QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
                    QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
                    QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
                    QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");
                });

                connect(&model, &ConcatModel::rowsRemoved, &context,
                        [&model] {
                    QCOMPARE(model.rowCount(), 0);
                });

                connect(&model, &ConcatModel::rowsAboutToBeInserted, &context,
                        [&model] {
                    QCOMPARE(model.rowCount(), 0);
                });

                proxy1.setSourceModel(sourceModel5);
            }

            QCOMPARE(signalsSpy.count(), 4);

            QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.count(), 1);
            QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(1), 0);
            QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.at(0).at(2), 1);

            QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 1);

            QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.count(), 1);
            QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.at(0).at(0), QModelIndex{});
            QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.at(0).at(1), 0);
            QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.at(0).at(2), 2);

            QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 1);

            QCOMPARE(model.rowCount(), 3);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 11);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 12);
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 13);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "color")), "pink");
        }
    }

    void modelResetWhenNotEmptyWithPropagateResetsTest()
    {
        QQmlEngine engine;
        ConcatModel model;
        model.setPropagateResets(true);

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });
        ListModelWrapper sourceModel2(engine, QJsonArray {
            QJsonObject {{ "key", 3}},
            QJsonObject {{ "key", 4}},
            QJsonObject {{ "key", 5}}
        });
        ListModelWrapper sourceModel3(engine);

        ListModelWrapper sourceModel4(engine);
        ListModelWrapper sourceModel5(engine, QJsonArray {
            QJsonObject {{ "color", "red" }, { "name", "a" }, { "key", 11}},
            QJsonObject {{ "color", "blue" }, { "name", "b" }, { "key", 12}},
            QJsonObject {{ "color", "pink" }, { "name", "c" }, { "key", 13}}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        IdentityModel proxy1, proxy2, proxy3;

        proxy1.setSourceModel(sourceModel1);
        proxy2.setSourceModel(sourceModel2);
        proxy3.setSourceModel(sourceModel3);

        source1.setModel(&proxy1);
        source2.setModel(&proxy2);
        source3.setModel(&proxy3);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        QCOMPARE(model.rowCount(), 5);
        QCOMPARE(roles.count(), 3);

        // reset to empty model
        {
            ModelSignalsSpy signalsSpy(&model);

            // checking validity inside modelAboutToBeReset signal
            {
                QObject context;
                connect(&model, &ConcatModel::modelAboutToBeReset, &context,
                        [this, &model, &roles] {
                    QCOMPARE(model.rowCount(), 5);

                    QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 4);
                    QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "color")), {});
                });

                proxy2.setSourceModel(sourceModel4);
            }

            QCOMPARE(signalsSpy.count(), 2);

            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 1);

            QCOMPARE(model.rowCount(), 2);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");

            // insert some data to check if roles are re-initialized properly
            sourceModel4.append(QJsonArray {
                QJsonObject {{ "color", "purple"}, { "key", 3} },
                QJsonObject {{ "color", "green" }, { "key", 4}}
            });

            QCOMPARE(model.rowCount(), 4);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 3);
            QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 4);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "color")), "purple");
            QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "color")), "green");

            sourceModel4.clear();
        }
        // reset to not empty model
        {
            ModelSignalsSpy signalsSpy(&model);

            // checking validity inside modelAboutToBeReset signal
            {
                QObject context;
                connect(&model, &ConcatModel::modelAboutToBeReset, &context,
                        [this, &model, &roles] {
                    QCOMPARE(model.rowCount(), 2);

                    QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 1);
                    QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 2);
                    QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
                    QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");
                });

                proxy1.setSourceModel(sourceModel5);
            }

            QCOMPARE(signalsSpy.count(), 2);

            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 1);

            QCOMPARE(model.rowCount(), 3);

            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 11);
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 12);
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 13);
            QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "color")), "red");
            QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "color")), "blue");
            QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "color")), "pink");
        }
    }

    // Two sources based on the same model are reset at the same time, calls from
    // both are interleaved.
    void sharedSourceModelResetTest()
    {
        TestModel sourceModel({
            { "name", { "A1", "B1", "A2" }},
            { "group", { "a", "b", "a" }}
        });

        QSortFilterProxyModel proxy1, proxy2;
        proxy1.setFilterRole(1);
        proxy1.setFilterFixedString("b");
        proxy1.setSourceModel(&sourceModel);
        proxy2.setFilterRole(1);
        proxy2.setFilterFixedString("a");
        proxy2.setSourceModel(&sourceModel);

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&proxy1);
        source2.setModel(&proxy2);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        const auto nameRole = roleForName(model.roleNames(), "name");
        const auto names = [nameRole](const QAbstractItemModel& model) {
            QStringList names;

            for (auto i = 0; i < model.rowCount(); i++)
                names << model.index(i, 0).data(nameRole).toString();

            return names;
        };

        QAbstractItemModelTester tester(&model);
        QSortFilterProxyModel topProxy;
        topProxy.setSourceModel(&model);

        QCOMPARE(names(model), QStringList({ "B1", "A1", "A2" }));
        QCOMPARE(names(topProxy), names(model));

        // content visible to the consumers just before and after removals
        QList<QStringList> contents;
        const auto storeContent = [&] { contents << names(model); };

        connect(&model, &QAbstractItemModel::rowsAboutToBeRemoved,
                this, storeContent);
        connect(&model, &QAbstractItemModel::rowsRemoved, this, storeContent);

        ModelSignalsSpy signalsSpy(&model);

        sourceModel.reset({
            { "name", { "A3", "B2", "A4" }},
            { "group", { "a", "b", "a" }}
        });

        QCOMPARE(contents, QList<QStringList>({
            { "B1", "A1", "A2" }, { "A1", "A2" }, { "A1", "A2" }, {}
        }));

        QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsRemovedSpy.at(0).at(1), 0);
        QCOMPARE(signalsSpy.rowsRemovedSpy.at(0).at(2), 0);
        QCOMPARE(signalsSpy.rowsRemovedSpy.at(1).at(1), 0);
        QCOMPARE(signalsSpy.rowsRemovedSpy.at(1).at(2), 1);

        QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsInsertedSpy.at(0).at(1), 0);
        QCOMPARE(signalsSpy.rowsInsertedSpy.at(0).at(2), 0);
        QCOMPARE(signalsSpy.rowsInsertedSpy.at(1).at(1), 1);
        QCOMPARE(signalsSpy.rowsInsertedSpy.at(1).at(2), 2);

        QCOMPARE(names(model), QStringList({ "B2", "A3", "A4" }));
        QCOMPARE(names(topProxy), names(model));
    }

    void sharedSourceModelInsertionAndRemovalTest_data()
    {
        QTest::addColumn<bool>("useProxies");

        QTest::newRow("the same model") << false;
        QTest::newRow("proxies of the same model") << true;
    }

    // Notifications from sources based on the same model are interleaved,
    // operations on the concat model must be notified one after another.
    void sharedSourceModelInsertionAndRemovalTest()
    {
        QFETCH(bool, useProxies);

        TestModel sourceModel(QList<QString>{ "name" });

        QIdentityProxyModel proxy1, proxy2;
        proxy1.setSourceModel(&sourceModel);
        proxy2.setSourceModel(&sourceModel);

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(useProxies ? static_cast<QAbstractItemModel*>(&proxy1)
                                    : &sourceModel);
        source2.setModel(useProxies ? static_cast<QAbstractItemModel*>(&proxy2)
                                    : &sourceModel);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        const auto names = [this, &model] {
            const auto role = roleForName(model.roleNames(), "name");
            QStringList names;

            for (auto i = 0; i < model.rowCount(); i++)
                names << model.index(i, 0).data(role).toString();

            return names;
        };

        QAbstractItemModelTester tester(&model);

        // content visible to the consumers for every signal
        QList<QStringList> contents;
        const auto storeContent = [&] { contents << names(); };

        connect(&model, &QAbstractItemModel::rowsAboutToBeInserted,
                this, storeContent);
        connect(&model, &QAbstractItemModel::rowsInserted, this, storeContent);
        connect(&model, &QAbstractItemModel::rowsAboutToBeRemoved,
                this, storeContent);
        connect(&model, &QAbstractItemModel::rowsRemoved, this, storeContent);

        // the first insertion, all rows are announced at once
        sourceModel.append({ "A" });
        QCOMPARE(contents, QList<QStringList>({ {}, { "A", "A" }}));

        sourceModel.append({ "C" });
        QCOMPARE(names(), QStringList({ "A", "C", "A", "C" }));

        contents.clear();
        sourceModel.insert(1, { "B" });
        QCOMPARE(contents, QList<QStringList>({
            { "A", "C", "A", "C" }, { "A", "B", "C", "A", "C" },
            { "A", "B", "C", "A", "C" }, { "A", "B", "C", "A", "B", "C" }
        }));

        QList<QPersistentModelIndex> indexes;
        for (auto i = 0; i < model.rowCount(); i++)
            indexes << model.index(i, 0);

        contents.clear();
        sourceModel.remove(1);
        QCOMPARE(contents, QList<QStringList>({
            { "A", "B", "C", "A", "B", "C" }, { "A", "C", "A", "B", "C" },
            { "A", "C", "A", "B", "C" }, { "A", "C", "A", "C" }
        }));

        QList<int> rows;
        for (const auto& index : std::as_const(indexes))
            rows << index.row();

        QCOMPARE(rows, QList<int>({ 0, -1, 1, 2, -1, 3 }));
    }

    // Methods mapping rows must be consistent with the exposed content also
    // when the source model contains rows which are not exposed.
    void rowsMappingDuringInsertionAndRemovalTest()
    {
        TestModel sourceModel({{ "name", { "A", "B", "C" }}});

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source;
        source.setModel(&sourceModel);
        sources.append(&sources, &source);

        QCOMPARE(model.fromSourceRow(&sourceModel, 0), -1);

        model.componentComplete();

        QList<int> toSource, fromSource;

        const auto storeMapping = [&] {
            toSource.clear();
            fromSource.clear();

            for (auto i = 0; i < model.rowCount(); i++)
                toSource << model.sourceModelRow(i);
            for (auto i = 0; i < sourceModel.rowCount(); i++)
                fromSource << model.fromSourceRow(&sourceModel, i);
        };

        connect(&model, &QAbstractItemModel::rowsRemoved, this, storeMapping);
        sourceModel.remove(1);

        // "B" is still in the source model
        QCOMPARE(toSource, QList<int>({ 0, 2 }));
        QCOMPARE(fromSource, QList<int>({ 0, -1, 1 }));

        connect(&model, &QAbstractItemModel::rowsAboutToBeInserted,
                this, storeMapping);
        sourceModel.insert(0, { "D" });

        // "D" is already in the source model
        QCOMPARE(toSource, QList<int>({ 1, 2 }));
        QCOMPARE(fromSource, QList<int>({ -1, 0, 1 }));

        storeMapping();
        QCOMPARE(toSource, QList<int>({ 0, 1, 2 }));
        QCOMPARE(fromSource, QList<int>({ 0, 1, 2 }));
    }

    void rowsMappingDuringMoveTest()
    {
        QQmlEngine engine;
        ListModelWrapper sourceModel(engine, QJsonArray {
            QJsonObject {{ "name", "A" }}, QJsonObject {{ "name", "B" }},
            QJsonObject {{ "name", "C" }}, QJsonObject {{ "name", "D" }}
        });

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source;
        source.setModel(sourceModel);
        sources.append(&sources, &source);

        model.componentComplete();

        QList<int> toSource, fromSource;

        connect(&model, &QAbstractItemModel::rowsAboutToBeMoved, this, [&] {
            toSource.clear();
            fromSource.clear();

            for (auto i = 0; i < model.rowCount(); i++) {
                toSource << model.sourceModelRow(i);
                fromSource << model.fromSourceRow(sourceModel, i);
            }
        });

        // rows are already moved in the source model: "C", "A", "B", "D"
        sourceModel.move(0, 1, 2);
        QCOMPARE(toSource, QList<int>({ 1, 2, 0, 3 }));
        QCOMPARE(fromSource, QList<int>({ 2, 0, 1, 3 }));

        // and back: "A", "B", "C", "D"
        sourceModel.move(1, 0, 2);
        QCOMPARE(toSource, QList<int>({ 2, 0, 1, 3 }));
        QCOMPARE(fromSource, QList<int>({ 1, 2, 0, 3 }));
    }

    void dataChangeDuringSourceModelUpdateTest_data()
    {
        QTest::addColumn<QString>("operation");
        QTest::addColumn<bool>("finished");
        QTest::addColumn<bool>("connectedFirst");

        const auto operations = {
            "insert first", "insert", "append", "remove first", "remove",
            "remove last", "move down", "move up", "reset"
        };

        for (const auto operation : operations)
            for (const auto finished : { false, true })
                for (const auto connectedFirst : { false, true })
                    QTest::addRow("%s, %s, connected %s concat model", operation,
                                  finished ? "finished" : "about to be started",
                                  connectedFirst ? "before" : "after")
                            << operation << finished << connectedFirst;
    }

    // Rows of the source model are changed in response to the signals of
    // another change, before or after ConcatModel is notified about it.
    void dataChangeDuringSourceModelUpdateTest()
    {
        QFETCH(QString, operation);
        QFETCH(bool, finished);
        QFETCH(bool, connectedFirst);

        for (auto changedRow = 0; changedRow < 6; changedRow++) {
            QStringListModel sourceModel1({ "A", "B", "C", "D" });
            QStringListModel sourceModel2({ "X", "Y" });

            const auto change = [&] {
                if (changedRow < sourceModel1.rowCount())
                    sourceModel1.setData(sourceModel1.index(changedRow), "new");
            };

            const auto connectChange = [&] {
                using Model = QAbstractItemModel;

                if (operation.startsWith("insert") || operation == "append")
                    finished ? connect(&sourceModel1, &Model::rowsInserted, this, change)
                             : connect(&sourceModel1, &Model::rowsAboutToBeInserted, this, change);
                else if (operation.startsWith("remove"))
                    finished ? connect(&sourceModel1, &Model::rowsRemoved, this, change)
                             : connect(&sourceModel1, &Model::rowsAboutToBeRemoved, this, change);
                else if (operation.startsWith("move"))
                    finished ? connect(&sourceModel1, &Model::rowsMoved, this, change)
                             : connect(&sourceModel1, &Model::rowsAboutToBeMoved, this, change);
                else
                    finished ? connect(&sourceModel1, &Model::modelReset, this, change)
                             : connect(&sourceModel1, &Model::modelAboutToBeReset, this, change);
            };

            if (connectedFirst)
                connectChange();

            ConcatModel model;
            QQmlListProperty<SourceModel> sources = model.sources();

            SourceModel source1, source2, source3;
            source1.setModel(&sourceModel1);
            source2.setModel(&sourceModel2);
            source3.setModel(&sourceModel1);
            sources.append(&sources, &source1);
            sources.append(&sources, &source2);
            sources.append(&sources, &source3);

            model.componentComplete();

            QAbstractItemModelTester tester(&model);

            if (!connectedFirst)
                connectChange();

            const auto role = roleForName(model.roleNames(), "display");

            const auto value = [&](int row) {
                return model.data(model.index(row), role).toString();
            };

            const auto content = [&] {
                QStringList content;
                for (auto i = 0; i < model.rowCount(); i++)
                    content << value(i);
                return content;
            };

            // content tracked in the same way as views do, only announced rows
            // are read
            QStringList tracked = content();
            auto invalidChanges = 0;

            connect(&model, &ConcatModel::rowsInserted, this,
                    [&](const QModelIndex&, int first, int last) {
                for (auto i = first; i <= last; i++)
                    tracked.insert(i, value(i));
            });
            connect(&model, &ConcatModel::rowsRemoved, this,
                    [&](const QModelIndex&, int first, int last) {
                tracked.remove(first, last - first + 1);
            });
            connect(&model, &ConcatModel::rowsMoved, this,
                    [&](const QModelIndex&, int first, int last,
                        const QModelIndex&, int destination) {
                const auto moved = tracked.mid(first, last - first + 1);
                tracked.remove(first, moved.size());

                if (destination > last)
                    destination -= moved.size();

                for (auto i = 0; i < moved.size(); i++)
                    tracked.insert(destination + i, moved[i]);
            });
            connect(&model, &ConcatModel::dataChanged, this,
                    [&](const QModelIndex& topLeft, const QModelIndex& bottomRight) {
                if (!topLeft.isValid() || !bottomRight.isValid()) {
                    invalidChanges++;
                    return;
                }

                for (auto i = topLeft.row(); i <= bottomRight.row(); i++)
                    tracked[i] = value(i);
            });

            if (operation == "insert first")
                sourceModel1.insertRows(0, 2);
            else if (operation == "insert")
                sourceModel1.insertRows(2, 1);
            else if (operation == "append")
                sourceModel1.insertRows(4, 2);
            else if (operation == "remove first")
                sourceModel1.removeRows(0, 1);
            else if (operation == "remove")
                sourceModel1.removeRows(1, 2);
            else if (operation == "remove last")
                sourceModel1.removeRows(3, 1);
            else if (operation == "move down")
                sourceModel1.moveRows({}, 0, 1, {}, 3);
            else if (operation == "move up")
                sourceModel1.moveRows({}, 2, 2, {}, 1);
            else
                sourceModel1.setStringList({ "E", "F", "G" });

            QCOMPARE(content(), sourceModel1.stringList()
                     + sourceModel2.stringList() + sourceModel1.stringList());
            QCOMPARE(tracked, content());
            QCOMPARE(invalidChanges, 0);
        }
    }

    void dataChangeOfHiddenRowsTest()
    {
        QStringListModel sourceModel({ "A", "B", "C" });

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        // connected before the concat model
        std::function<void()> handler = [] {};
        connect(&sourceModel, &QAbstractItemModel::rowsInserted, this,
                [&handler] { handler(); });

        SourceModel source;
        source.setModel(&sourceModel);
        sources.append(&sources, &source);

        model.componentComplete();

        QList<std::pair<int, int>> changes;
        connect(&model, &ConcatModel::dataChanged, this,
                [&](const QModelIndex& topLeft, const QModelIndex& bottomRight) {
            changes << std::pair { topLeft.row(), bottomRight.row() };
        });

        const auto change = [&](int first, int last) {
            emit sourceModel.dataChanged(sourceModel.index(first),
                                         sourceModel.index(last));
        };

        // rows 1 and 2 are already in the source model but not exposed yet
        handler = [&] {
            change(1, 2);
            change(0, 1);
            change(2, 3);
            change(0, 4);
        };
        sourceModel.insertRows(1, 2);

        QCOMPARE(changes, (QList<std::pair<int, int>> {
            { 0, 0 }, { 1, 1 }, { 0, 2 }
        }));

        // all rows are exposed
        changes.clear();
        change(1, 2);
        QCOMPARE(changes, (QList<std::pair<int, int>> {{ 1, 2 }}));
    }

    void rowsMappingDuringResetTest()
    {
        TestModel sourceModel1({{ "name", { "A", "B" }}});
        TestModel sourceModel2({{ "name", { "C", "D" }}});

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&sourceModel1);
        source2.setModel(&sourceModel2);
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        QList<int> fromSource;

        connect(&model, &QAbstractItemModel::rowsRemoved, this, [&] {
            fromSource << model.fromSourceRow(&sourceModel1, 0)
                       << model.fromSourceRow(&sourceModel1, 1)
                       << model.fromSourceRow(&sourceModel2, 0);
        });

        // "A" and "B" are still in the source model
        sourceModel1.reset();
        QCOMPARE(fromSource, QList<int>({ -1, -1, 0 }));
        QCOMPARE(model.fromSourceRow(&sourceModel1, 1), 1);
    }

    void sharedSourceModelMoveTest_data()
    {
        QTest::addColumn<bool>("useProxies");
        QTest::addColumn<int>("from");
        QTest::addColumn<int>("to");
        QTest::addColumn<int>("count");
        QTest::addColumn<QStringList>("expected");

        for (auto useProxies : { false, true }) {
            const QByteArray prefix = useProxies ? "proxies, " : "the same model, ";

            QTest::newRow(prefix + "down")
                    << useProxies << 0 << 2 << 1
                    << QStringList { "B", "C", "A", "D" };
            QTest::newRow(prefix + "up")
                    << useProxies << 3 << 1 << 1
                    << QStringList { "A", "D", "B", "C" };
            QTest::newRow(prefix + "multiple rows down")
                    << useProxies << 0 << 1 << 3
                    << QStringList { "D", "A", "B", "C" };
            QTest::newRow(prefix + "multiple rows up")
                    << useProxies << 2 << 0 << 2
                    << QStringList { "C", "D", "A", "B" };
        }
    }

    // Moves in sources based on the same model are interleaved, they must be
    // notified one after another, with content consistent with the signals.
    void sharedSourceModelMoveTest()
    {
        QFETCH(bool, useProxies);
        QFETCH(int, from);
        QFETCH(int, to);
        QFETCH(int, count);
        QFETCH(QStringList, expected);

        QQmlEngine engine;
        ListModelWrapper sourceModel(engine, QJsonArray {
            QJsonObject {{ "name", "A" }}, QJsonObject {{ "name", "B" }},
            QJsonObject {{ "name", "C" }}, QJsonObject {{ "name", "D" }}
        });

        IdentityModel proxy1, proxy2;
        proxy1.setSourceModel(sourceModel);
        proxy2.setSourceModel(sourceModel);

        SourceModel source1, source2;
        source1.setModel(useProxies ? &proxy1 : sourceModel.model());
        source2.setModel(useProxies ? &proxy2 : sourceModel.model());

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        const auto role = roleForName(model.roleNames(), "name");
        const auto names = [&model, role] {
            QStringList names;

            for (auto i = 0; i < model.rowCount(); i++)
                names << model.index(i, 0).data(role).toString();

            return names;
        };

        const QStringList initial { "A", "B", "C", "D" };
        QCOMPARE(names(), initial + initial);

        QList<QPersistentModelIndex> indexes;
        for (auto i = 0; i < model.rowCount(); i++)
            indexes << model.index(i, 0);

        QAbstractItemModelTester tester(&model);

        // content visible to the consumers for every signal
        QList<QStringList> contents;
        const auto storeContent = [&] { contents << names(); };

        connect(&model, &QAbstractItemModel::rowsAboutToBeMoved,
                this, storeContent);
        connect(&model, &QAbstractItemModel::rowsMoved, this, storeContent);

        ModelSignalsSpy signalsSpy(&model);
        sourceModel.move(from, to, count);

        QCOMPARE(signalsSpy.count(), 4);
        QCOMPARE(signalsSpy.rowsAboutToBeMovedSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsMovedSpy.count(), 2);

        for (auto i = 0; i < 2; i++) {
            const auto& arguments = signalsSpy.rowsMovedSpy.at(i);
            const auto prefix = i * 4;

            QCOMPARE(arguments, signalsSpy.rowsAboutToBeMovedSpy.at(i));
            QCOMPARE(arguments.at(1), prefix + from);
            QCOMPARE(arguments.at(2), prefix + from + count - 1);
            QCOMPARE(arguments.at(4), prefix + (to > from ? to + count : to));
        }

        QCOMPARE(contents, QList<QStringList>({
            initial + initial, expected + initial,
            expected + initial, expected + expected
        }));

        for (auto i = 0; i < indexes.size(); i++)
            QCOMPARE(indexes.at(i).data(role).toString(), initial.at(i % 4));
    }

    void sharedSourceModelMoveWithLayoutChangeTest_data()
    {
        QTest::addColumn<bool>("sortingProxyFirst");

        QTest::newRow("sorting proxy connected first") << true;
        QTest::newRow("sorting proxy connected last") << false;
    }

    // QSortFilterProxyModel exposes move as a layout change. When it overlaps
    // with a regular move, they are exposed as a single layout change.
    void sharedSourceModelMoveWithLayoutChangeTest()
    {
        QFETCH(bool, sortingProxyFirst);

        QQmlEngine engine;
        ListModelWrapper sourceModel(engine, QJsonArray {
            QJsonObject {{ "name", "A" }}, QJsonObject {{ "name", "B" }},
            QJsonObject {{ "name", "C" }}
        });

        QSortFilterProxyModel proxy;
        SourceModel source1, source2;
        source1.setModel(sourceModel);
        source2.setModel(&proxy);

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        if (sortingProxyFirst)
            proxy.setSourceModel(sourceModel);

        model.componentComplete();

        if (!sortingProxyFirst)
            proxy.setSourceModel(sourceModel);

        QCOMPARE(model.rowCount(), 6);

        const auto role = roleForName(model.roleNames(), "name");

        QList<QPersistentModelIndex> indexes;
        for (auto i = 0; i < model.rowCount(); i++)
            indexes << model.index(i, 0);

        QAbstractItemModelTester tester(&model);
        ModelSignalsSpy signalsSpy(&model);

        sourceModel.move(0, 2);

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.layoutAboutToBeChangedSpy.count(), 1);
        QCOMPARE(signalsSpy.layoutChangedSpy.count(), 1);

        const QStringList initial { "A", "B", "C" };
        const QStringList expected { "B", "C", "A" };

        for (auto i = 0; i < model.rowCount(); i++) {
            QCOMPARE(model.index(i, 0).data(role).toString(), expected.at(i % 3));
            QCOMPARE(indexes.at(i).data(role).toString(), initial.at(i % 3));
            QCOMPARE(indexes.at(i).row() / 3, i / 3);
        }

        // regular moves are still possible afterwards
        source2.setModel(nullptr);
        sourceModel.move(0, 2);

        QCOMPARE(signalsSpy.rowsMovedSpy.count(), 1);
        QCOMPARE(signalsSpy.layoutChangedSpy.count(), 1);
    }

    void sharedSourceModelResetWithPropagateResetsTest()
    {
        TestModel sourceModel(QList<QString>{ "name" });

        QIdentityProxyModel proxy1, proxy2;
        proxy1.setSourceModel(&sourceModel);
        proxy2.setSourceModel(&sourceModel);

        ConcatModel model;
        model.setPropagateResets(true);
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&proxy1);
        source2.setModel(&proxy2);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        const auto names = [this, &model] {
            const auto role = roleForName(model.roleNames(), "name");
            QStringList names;

            for (auto i = 0; i < model.rowCount(); i++)
                names << model.index(i, 0).data(role).toString();

            return names;
        };

        QAbstractItemModelTester tester(&model);

        // initialization by the first source in the middle of the reset
        sourceModel.reset({{ "name", { "A", "B" }}});
        QCOMPARE(names(), QStringList({ "A", "B", "A", "B" }));

        ModelSignalsSpy signalsSpy(&model);
        sourceModel.reset({{ "name", { "C" }}});

        QCOMPARE(names(), QStringList({ "C", "C" }));
        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
        QCOMPARE(signalsSpy.modelResetSpy.count(), 1);
    }

    void sharedSourceModelLayoutChangeTest_data()
    {
        QTest::addColumn<QString>("sourcesType");
        QTest::addColumn<bool>("rowsRemoved");

        for (auto removed : { false, true }) {
            const QByteArray suffix = removed ? ", rows removed" : "";

            QTest::newRow("the same model" + suffix) << "direct" << removed;
            QTest::newRow("proxies" + suffix) << "identity" << removed;
            QTest::newRow("sorting proxies" + suffix) << "sorting" << removed;
        }
    }

    // Overlapping layout changes of sources based on the same model are exposed
    // as a single layout change.
    void sharedSourceModelLayoutChangeTest()
    {
        QFETCH(QString, sourcesType);
        QFETCH(bool, rowsRemoved);

        TestModel sourceModel({{ "name", { "A", "B", "C", "D" }}});
        TestModel otherModel({{ "name", { "X", "Y" }}});

        QIdentityProxyModel identity1, identity2;
        identity1.setSourceModel(&sourceModel);
        identity2.setSourceModel(&sourceModel);

        QSortFilterProxyModel sorting1, sorting2;
        sorting1.setSortRole(0);
        sorting2.setSortRole(0);
        sorting1.setSourceModel(&sourceModel);
        sorting2.setSourceModel(&sourceModel);
        sorting1.sort(0, Qt::AscendingOrder);
        sorting2.sort(0, Qt::DescendingOrder);

        SourceModel source1, source2, source3;
        source2.setModel(&otherModel);

        if (sourcesType == "direct") {
            source1.setModel(&sourceModel);
            source3.setModel(&sourceModel);
        } else if (sourcesType == "identity") {
            source1.setModel(&identity1);
            source3.setModel(&identity2);
        } else {
            source1.setModel(&sorting1);
            source3.setModel(&sorting2);
        }

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        model.componentComplete();
        QCOMPARE(model.rowCount(), 10);

        const auto role = roleForName(model.roleNames(), "name");

        QList<QPersistentModelIndex> indexes;
        QStringList names;

        for (auto i = 0; i < model.rowCount(); i++) {
            indexes << model.index(i, 0);
            names << model.index(i, 0).data(role).toString();
        }

        QAbstractItemModelTester tester(&model);
        ModelSignalsSpy signalsSpy(&model);

        if (rowsRemoved)
            sourceModel.removeEverySecond();
        else
            sourceModel.invert();

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.layoutAboutToBeChangedSpy.count(), 1);
        QCOMPARE(signalsSpy.layoutChangedSpy.count(), 1);
        QCOMPARE(model.rowCount(), rowsRemoved ? 6 : 10);

        for (auto i = 0; i < indexes.size(); i++) {
            // "A" and "C" are removed by removeEverySecond()
            const auto removed = rowsRemoved
                    && (names.at(i) == "A" || names.at(i) == "C");

            QCOMPARE(indexes.at(i).isValid(), !removed);

            if (!removed)
                QCOMPARE(indexes.at(i).data(role).toString(), names.at(i));
        }
    }

    void layoutChangeWithAdditionTest()
    {
        LayoutChangingModel sourceModel1;
        TestModel sourceModel2({{ "name", { "X", "Y" }}});

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&sourceModel1);
        source2.setModel(&sourceModel2);
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        sourceModel1.setNames({ "A", "B" });
        model.componentComplete();

        QList<QPersistentModelIndex> indexes;
        for (auto i = 0; i < model.rowCount(); i++)
            indexes << model.index(i, 0);

        // rows of the first source are moved behind its previous range
        sourceModel1.setNames({ "C", "D", "E", "B", "A" });

        QList<int> rows;
        for (const auto& index : std::as_const(indexes))
            rows << index.row();

        QCOMPARE(model.rowCount(), 7);
        QCOMPARE(rows, QList<int>({ 4, 3, 5, 6 }));
    }

    void replacingModelDuringLayoutChangeTest()
    {
        TestModel sourceModel1({{ "name", { "A", "B" }}});
        TestModel sourceModel2({{ "name", { "C", "D" }}});
        TestModel replacement(QList<QPair<QString, QVariantList>>{{ "name", { "E" }}});

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&sourceModel1);
        source2.setModel(&sourceModel2);
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();

        QAbstractItemModelTester tester(&model);

        // connected after the concat model, called in the middle of the change
        connect(&sourceModel1, &QAbstractItemModel::layoutAboutToBeChanged,
                this, [&] { source1.setModel(&replacement); });

        ModelSignalsSpy signalsSpy(&model);

        QTest::ignoreMessage(QtWarningMsg,
                             "ConcatModel: replacing a source model during a "
                             "layout change is not supported.");
        sourceModel1.invert();

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(signalsSpy.layoutAboutToBeChangedSpy.count(), 1);
        QCOMPARE(signalsSpy.layoutChangedSpy.count(), 1);

        sourceModel2.invert();

        QCOMPARE(signalsSpy.layoutAboutToBeChangedSpy.count(), 2);
        QCOMPARE(signalsSpy.layoutChangedSpy.count(), 2);
    }

    // Reset of the first source initializes the concat model in the middle of
    // the reset of the second one, whose rows are already available.
    void sharedSourceModelResetWhenNotInitializedTest()
    {
        TestModel sourceModel(QList<QString>{ "name" });

        QIdentityProxyModel proxy1, proxy2;
        proxy1.setSourceModel(&sourceModel);
        proxy2.setSourceModel(&sourceModel);

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&proxy1);
        source2.setModel(&proxy2);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();
        QCOMPARE(model.rowCount(), 0);

        QAbstractItemModelTester tester(&model);
        sourceModel.reset({{ "name", { "A", "B" }}});

        QCOMPARE(model.rowCount(), 4);

        const auto nameRole = roleForName(model.roleNames(), "name");
        QCOMPARE(model.index(0).data(nameRole), "A");
        QCOMPARE(model.index(1).data(nameRole), "B");
        QCOMPARE(model.index(2).data(nameRole), "A");
        QCOMPARE(model.index(3).data(nameRole), "B");
    }

    void sameModelUsedMultipleTimesTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "color", "red" }},
            QJsonObject {{ "key", 2}, { "color", "blue" }}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;

        source1.setModel(sourceModel);
        source2.setModel(sourceModel);
        source3.setModel(sourceModel);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        QCOMPARE(model.rowCount(), 6);
        QCOMPARE(roles.count(), 3);

        QSignalSpy rowsAboutToBeInsertedSpy(
                    &model, &ConcatModel::rowsAboutToBeInserted);
        QSignalSpy rowsInsertedSpy(&model, &ConcatModel::rowsInserted);

        sourceModel.insert(1, QJsonObject {{ "key", 15 }, { "color", "black" }});

        QCOMPARE(model.rowCount(), 9);

        QCOMPARE(rowsAboutToBeInsertedSpy.count(), 3);
        QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(1), 1);
        QCOMPARE(rowsAboutToBeInsertedSpy.at(0).at(2), 1);
        QCOMPARE(rowsAboutToBeInsertedSpy.at(1).at(0), QModelIndex{});
        QCOMPARE(rowsAboutToBeInsertedSpy.at(1).at(1), 4);
        QCOMPARE(rowsAboutToBeInsertedSpy.at(1).at(2), 4);
        QCOMPARE(rowsAboutToBeInsertedSpy.at(2).at(0), QModelIndex{});
        QCOMPARE(rowsAboutToBeInsertedSpy.at(2).at(1), 7);
        QCOMPARE(rowsAboutToBeInsertedSpy.at(2).at(2), 7);

        QCOMPARE(rowsInsertedSpy.count(), 3);
        QCOMPARE(rowsInsertedSpy.at(0).at(0), QModelIndex{});
        QCOMPARE(rowsInsertedSpy.at(0).at(1), 1);
        QCOMPARE(rowsInsertedSpy.at(0).at(2), 1);
        QCOMPARE(rowsInsertedSpy.at(1).at(0), QModelIndex{});
        QCOMPARE(rowsInsertedSpy.at(1).at(1), 4);
        QCOMPARE(rowsInsertedSpy.at(1).at(2), 4);
        QCOMPARE(rowsInsertedSpy.at(2).at(0), QModelIndex{});
        QCOMPARE(rowsInsertedSpy.at(2).at(1), 7);
        QCOMPARE(rowsInsertedSpy.at(2).at(2), 7);

        QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
        sourceModel.setProperty(0, "key", 0);

        QCOMPARE(model.rowCount(), 9);

        QCOMPARE(dataChangedSpy.count(), 3);
        QCOMPARE(dataChangedSpy.at(0).at(0), model.index(0, 0));
        QCOMPARE(dataChangedSpy.at(0).at(1), model.index(0, 0));
        QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                 { roleForName(roles, "key") });

        QCOMPARE(dataChangedSpy.at(1).at(0), model.index(3, 0));
        QCOMPARE(dataChangedSpy.at(1).at(1), model.index(3, 0));
        QCOMPARE(dataChangedSpy.at(1).at(2).value<QVector<int>>(),
                 { roleForName(roles, "key") });

        QCOMPARE(dataChangedSpy.at(2).at(0), model.index(6, 0));
        QCOMPARE(dataChangedSpy.at(2).at(1), model.index(6, 0));
        QCOMPARE(dataChangedSpy.at(2).at(2).value<QVector<int>>(),
                 { roleForName(roles, "key") });

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "key")), 0);
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "key")), 15);
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "key")), 2);
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "key")), 0);
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "key")), 15);
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "key")), 2);
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "key")), 0);
        QCOMPARE(model.data(model.index(7, 0), roleForName(roles, "key")), 15);
        QCOMPARE(model.data(model.index(8, 0), roleForName(roles, "key")), 2);
    }

    void expectedRolesTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}},
            QJsonObject {{ "key", 2}},
            QJsonObject {{ "key", 3}}
        });
        ListModelWrapper sourceModel2(engine, QJsonArray {
            QJsonObject {{ "key", 4}, { "color", "red" }, { "name", "name 1"}},
            QJsonObject {{ "key", 5}, { "color", "blue" }, { "name", "name 2"}}
        });
        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "key", 6}, { "color", "red" }, { "value", 42}},
            QJsonObject {{ "key", 7}, { "color", "green" }, { "value", 43}}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3;
        source1.setModel(sourceModel1);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);

        model.setExpectedRoles({"key", "color", "value"});

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.componentComplete();

        auto roles = model.roleNames();

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(roles.size(), 4);

        std::set<QByteArray> roleNamesSet(roles.cbegin(), roles.cend());
        std::set<QByteArray> expectedRoleNamesSet({"key", "color", "value", "whichModel"});
        QCOMPARE(roleNamesSet, expectedRoleNamesSet);

        source2.setModel(sourceModel2);
        source3.setModel(sourceModel3);

        QCOMPARE(model.rowCount(), 7);
    }

    void markerRoleTest()
    {
        QQmlEngine engine;
        ConcatModel model;

        ListModelWrapper sourceModel1(engine, QJsonArray {
            QJsonObject {{ "key", 1}, { "balance", 11 }, { "name", "n1" }},
            QJsonObject {{ "key", 2},{ "balance", 12 }, { "name", "n2" }},
            QJsonObject {{ "key", 3},{ "balance", 13}, { "name", "n3" }},
        });

        ListModelWrapper sourceModel2(engine, QJsonArray {});

        ListModelWrapper sourceModel3(engine, QJsonArray {
            QJsonObject {{ "balance", 14 }, { "name", "n4" }, { "color", "red"}},
            QJsonObject {{ "balance", 15 }, { "name", "n5" }, { "color", "green"}},
            QJsonObject {{ "balance", 16 }, { "name", "n6" }, { "color", "blue"}},
            QJsonObject {{ "balance", 17 }, { "name", "n7" }, { "color", "pink"}},
        });

        ListModelWrapper sourceModel4(engine, QJsonArray {});

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2, source3, source4;
        source1.setModel(sourceModel1);
        source2.setModel(sourceModel2);
        source3.setModel(sourceModel3);
        source4.setModel(sourceModel4);

        source1.setMarkerRoleValue("model 1");
        source2.setMarkerRoleValue("model 2");
        source3.setMarkerRoleValue("model 3");
        source4.setMarkerRoleValue("model 4");

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        sources.append(&sources, &source3);
        sources.append(&sources, &source4);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.index(0, 0).isValid(), false);

        model.setMarkerRoleName("marker");

        model.componentComplete();

        QCOMPARE(model.markerRoleName(), "marker");
        QCOMPARE(source1.markerRoleValue(), "model 1");
        QCOMPARE(source2.markerRoleValue(), "model 2");
        QCOMPARE(source3.markerRoleValue(), "model 3");
        QCOMPARE(source4.markerRoleValue(), "model 4");

        QTest::ignoreMessage(QtWarningMsg,
                             "Property \"markerRoleName\" is intended to be "
                             "initialized once before roles initialization "
                             "and not modified later.");
        model.setMarkerRoleName("marker2");

        QCOMPARE(model.markerRoleName(), "marker");

        auto roles = model.roleNames();

        QCOMPARE(model.rowCount(), 7);
        QCOMPARE(roles.size(), 5);
        QVERIFY(roleForName(roles, "marker") != -1);

        QCOMPARE(model.data(model.index(0, 0), roleForName(roles, "marker")), "model 1");
        QCOMPARE(model.data(model.index(1, 0), roleForName(roles, "marker")), "model 1");
        QCOMPARE(model.data(model.index(2, 0), roleForName(roles, "marker")), "model 1");
        QCOMPARE(model.data(model.index(3, 0), roleForName(roles, "marker")), "model 3");
        QCOMPARE(model.data(model.index(4, 0), roleForName(roles, "marker")), "model 3");
        QCOMPARE(model.data(model.index(5, 0), roleForName(roles, "marker")), "model 3");
        QCOMPARE(model.data(model.index(6, 0), roleForName(roles, "marker")), "model 3");

        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            source1.setMarkerRoleValue("model 1_");

            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(0, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(2, 0));
            QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                     { roleForName(roles, "marker") });
        }
        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            source2.setMarkerRoleValue("model 2_");

            QCOMPARE(dataChangedSpy.count(), 0);
        }
        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            source3.setMarkerRoleValue("model 3_");

            QCOMPARE(dataChangedSpy.count(), 1);
            QCOMPARE(dataChangedSpy.at(0).at(0), model.index(3, 0));
            QCOMPARE(dataChangedSpy.at(0).at(1), model.index(6, 0));
            QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                     { roleForName(roles, "marker") });
        }
        {
            QSignalSpy dataChangedSpy(&model, &ConcatModel::dataChanged);
            source4.setMarkerRoleValue("model 4_");

            QCOMPARE(dataChangedSpy.count(), 0);
        }
    }

    void sortingTest() {
        QQmlEngine engine;

        auto source1 = R"([
            { "name": "D", "subname": "d1" },
            { "name": "A", "subname": "a1" },
            { "name": "B", "subname": "b1" },
            { "name": "C", "subname": "c1" },
            { "name": "B", "subname": "b2" },
            { "name": "C", "subname": "c2" }
        ])";

        auto source2 = R"([
            { "name": "A", "subname": "a1" },
            { "name": "G", "subname": "g1" },
            { "name": "F", "subname": "f1" },
            { "name": "C", "subname": "c1" }
        ])";

        ListModelWrapper sourceModel1(engine, source1);
        ListModelWrapper sourceModel2(engine, source2);

        QSortFilterProxyModel sfpm1;
        sfpm1.setSourceModel(sourceModel1);

        QSortFilterProxyModel sfpm2;
        sfpm2.setSourceModel(sourceModel2);

        ConcatModel model;

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel sm1, sm2;
        sm1.setModel(&sfpm1);
        sm2.setModel(&sfpm2);

        sources.append(&sources, &sm1);
        sources.append(&sources, &sm2);

        model.componentComplete();

        ModelSignalsSpy signalsSpy(&model);
        PersistentIndexesTester indexesTester(&model);

        sfpm1.setSortRole(1);
        sfpm1.sort(0, Qt::AscendingOrder);

        sfpm2.setSortRole(1);
        sfpm2.sort(0, Qt::DescendingOrder);

        auto roles = model.roleNames();

        QCOMPARE(model.data(model.index(0), roleForName(roles, "subname")), "a1");
        QCOMPARE(model.data(model.index(1), roleForName(roles, "subname")), "b1");
        QCOMPARE(model.data(model.index(2), roleForName(roles, "subname")), "b2");
        QCOMPARE(model.data(model.index(3), roleForName(roles, "subname")), "c1");
        QCOMPARE(model.data(model.index(4), roleForName(roles, "subname")), "c2");
        QCOMPARE(model.data(model.index(5), roleForName(roles, "subname")), "d1");
        QCOMPARE(model.data(model.index(6), roleForName(roles, "subname")), "g1");
        QCOMPARE(model.data(model.index(7), roleForName(roles, "subname")), "f1");
        QCOMPARE(model.data(model.index(8), roleForName(roles, "subname")), "c1");
        QCOMPARE(model.data(model.index(9), roleForName(roles, "subname")), "a1");

        QCOMPARE(sfpm1.roleNames().value(1), "subname");
        QVERIFY(indexesTester.compare());
    }

    void layoutChangeWithRemovalTest() {
        ConcatModel model;

        TestModel sourceModel1({
            { "name", { "name 1_1", "name 1_2", "name 1_3", "name 1_4" }}
        });

        TestModel sourceModel2({
            { "name", { "name 2_1", "name 2_2", "name 2_3" }}
        });

        QQmlListProperty<SourceModel> sources = model.sources();

        SourceModel source1, source2;
        source1.setModel(&sourceModel1);
        source2.setModel(&sourceModel2);

        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();
        QCOMPARE(model.rowCount(), 7);

        QPersistentModelIndex pmi1 = model.index(0);
        QPersistentModelIndex pmi2 = model.index(1);
        QPersistentModelIndex pmi3 = model.index(2);
        QPersistentModelIndex pmi4 = model.index(3);
        QPersistentModelIndex pmi5 = model.index(4);
        QPersistentModelIndex pmi6 = model.index(5);
        QPersistentModelIndex pmi7 = model.index(6);

        sourceModel1.removeEverySecond();
        QCOMPARE(model.rowCount(), 5);

        QCOMPARE(pmi1.isValid(), false);
        QCOMPARE(pmi2.isValid(), true);
        QCOMPARE(pmi3.isValid(), false);
        QCOMPARE(pmi4.isValid(), true);
        QCOMPARE(pmi5.isValid(), true);
        QCOMPARE(pmi6.isValid(), true);
        QCOMPARE(pmi7.isValid(), true);

        QCOMPARE(pmi2.row(), 0);
        QCOMPARE(pmi4.row(), 1);
        QCOMPARE(pmi5.row(), 2);
        QCOMPARE(pmi6.row(), 3);
        QCOMPARE(pmi7.row(), 4);

        sourceModel2.removeEverySecond();
        QCOMPARE(model.rowCount(), 3);

        auto roles = model.roleNames();

        QCOMPARE(model.data(model.index(0), roleForName(roles, "name")), "name 1_2");
        QCOMPARE(model.data(model.index(1), roleForName(roles, "name")), "name 1_4");
        QCOMPARE(model.data(model.index(2), roleForName(roles, "name")), "name 2_2");

        QCOMPARE(pmi1.isValid(), false);
        QCOMPARE(pmi2.isValid(), true);
        QCOMPARE(pmi3.isValid(), false);
        QCOMPARE(pmi4.isValid(), true);
        QCOMPARE(pmi5.isValid(), false);
        QCOMPARE(pmi6.isValid(), true);
        QCOMPARE(pmi7.isValid(), false);

        QCOMPARE(pmi2.row(), 0);
        QCOMPARE(pmi4.row(), 1);
        QCOMPARE(pmi6.row(), 2);
    }

    void sfpmTest() {
        // This test reproduces in C++ situation that happens in the following
        // QML code. The initial filtering is notified from a SFPM as
        // a layoutAboutToBeChanged/layoutChanged signals with row count change.
        // Concat model must manage properly row count update and persistent
        // indexes.
        //
        //    import QtQuick 2.15
        //    import QtQuick.Controls 2.15
        //
        //    import QtModelsToolkit 1.0
        //    import SortFilterProxyModel 0.2
        //
        //    Item {
        //        ListModel {
        //            id: src
        //            ListElement { name: "A" }
        //            ListElement { name: "D" }
        //            ListElement { name: "A" }
        //            ListElement { name: "Z" }
        //            ListElement { name: "A" }
        //        }
        //        SortFilterProxyModel {
        //            id: sfpm
        //            sourceModel: src
        //            filters: ValueFilter {
        //                roleName: "name"
        //                value: "A"
        //            }
        //        }
        //        ConcatModel {
        //            id: concat
        //            sources: SourceModel { model: sfpm }
        //        }
        //        Flow {
        //            Repeater {
        //                model: concat
        //                Button { text: model.name }
        //            }
        //        }
        //    }

        QQmlEngine engine;

        TestModel sourceModel({
            { "name", { "A", "B", "A" }},
            { "subname", { "a1", "b1", "a2" }}
        });

        qqsfpm::QQmlSortFilterProxyModel sfpm;
        ConcatModel model;

        ModelSignalsSpy signalsSpy(&sfpm);

        sfpm.classBegin();
        model.classBegin();

        qqsfpm::ValueFilter filter;
        filter.setRoleName("name");
        filter.setValue("A");
        sfpm.appendFilter(&filter);

        QList<int> layoutAboutToBeChangedSizes;
        QList<int> layoutChangedSizes;

        connect(&sfpm, &QAbstractItemModel::layoutAboutToBeChanged, this,
                [&sfpm, &layoutAboutToBeChangedSizes]() {
              layoutAboutToBeChangedSizes << sfpm.rowCount();
        });

        connect(&sfpm, &QAbstractItemModel::layoutChanged, this,
                [&sfpm, &layoutChangedSizes]() {
            layoutChangedSizes << sfpm.rowCount();
        });

        QQmlListProperty<SourceModel> sources = model.sources();
        SourceModel sm;
        sm.setModel(&sfpm);
        sources.append(&sources, &sm);
        sfpm.setSourceModel(&sourceModel);

        // The crucial part is the fact that concat model is completed before
        // SFPM. It triggers filtering reported via
        // layoutAboutToBeChanged/layoutChanged. The same behavior can be observed
        // also for two SFPMs, it's not specific to ConcatModel.
        model.componentComplete();
        sfpm.componentComplete();

        QVERIFY(layoutAboutToBeChangedSizes.size() > 0);
        QVERIFY(layoutAboutToBeChangedSizes.size()
                == layoutChangedSizes.size());

        // Checking whether the assumed circumstances have occurred. There should
        // be at least one pair of layoutAboutToBeChanged/layoutChanged where
        // on layoutAboutToBeChanged the count is smaller than in the following
        // layoutChanged.
        QList<int> diffs;

        for (auto i = 0; i < layoutAboutToBeChangedSizes.size(); i++)
            diffs << std::abs(layoutAboutToBeChangedSizes[i]
                              - layoutChangedSizes[i]);

        QVERIFY(std::accumulate(diffs.cbegin(), diffs.cend(), 0) != 0);

        QCOMPARE(model.rowCount(), 2);

        auto roles = model.roleNames();

        QCOMPARE(model.data(model.index(0), roleForName(roles, "subname")), "a1");
        QCOMPARE(model.data(model.index(1), roleForName(roles, "subname")), "a2");
    }

    void layoutChangeWithRowCountChangeBeforeInitializationTest_data() {
        QTest::addColumn<QString>("secondSourceChange");
        QTest::addColumn<bool>("propagateResets");

        QTest::newRow("insertion") << "insertion" << false;
        QTest::newRow("model swap") << "swap" << false;
        QTest::newRow("reset") << "reset" << false;
        QTest::newRow("reset, propagated") << "reset" << true;
    }

    void layoutChangeWithRowCountChangeBeforeInitializationTest() {
        // Mirrors an SFPM completed after the concat model: its initial
        // filtering is reported via layoutAboutToBeChanged/layoutChanged with
        // a row count change while the concat model is still empty (not
        // initialized). Rows of all sources must be announced once the concat
        // model becomes non-empty, whichever path makes it non-empty.
        QFETCH(QString, secondSourceChange);
        QFETCH(bool, propagateResets);

        LayoutChangingModel sourceModel1;
        TestModel sourceModel2(QList<QString>{ "name" });
        TestModel replacement(QList<QPair<QString, QVariantList>>{ { "name", { "C" }} });

        ConcatModel model;
        model.setPropagateResets(propagateResets);
        model.classBegin();

        // counts rows as announced to the consumers via the structural signals
        int signalledRows = 0;

        connect(&model, &QAbstractItemModel::rowsInserted, this,
                [&signalledRows](const QModelIndex&, int first, int last) {
            signalledRows += last - first + 1;
        });
        connect(&model, &QAbstractItemModel::rowsRemoved, this,
                [&signalledRows](const QModelIndex&, int first, int last) {
            signalledRows -= last - first + 1;
        });
        connect(&model, &QAbstractItemModel::modelReset, this,
                [&signalledRows, &model] { signalledRows = model.rowCount(); });

        QAbstractItemModelTester tester(
                    &model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        QQmlListProperty<SourceModel> sources = model.sources();
        SourceModel sm1, sm2;
        sm1.setModel(&sourceModel1);
        sm2.setModel(&sourceModel2);
        sources.append(&sources, &sm1);
        sources.append(&sources, &sm2);

        model.componentComplete();
        QCOMPARE(model.rowCount(), 0);

        sourceModel1.setNames({ "A", "B" });
        QCOMPARE(signalledRows, model.rowCount());

        if (secondSourceChange == "insertion")
            sourceModel2.append({ "C" });
        else if (secondSourceChange == "swap")
            sm2.setModel(&replacement);
        else
            sourceModel2.reset({ { "name", { "C" }} });

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(signalledRows, 3);

        auto roles = model.roleNames();
        QCOMPARE(model.data(model.index(0), roleForName(roles, "name")), "A");
        QCOMPARE(model.data(model.index(1), roleForName(roles, "name")), "B");
        QCOMPARE(model.data(model.index(2), roleForName(roles, "name")), "C");
    }

    // The first proxy initializes the concat model when the other one, based on
    // the same model, still reports no rows.
    void sharedSourceModelLayoutChangeBeforeInitializationTest() {
        LayoutChangingModel sourceModel;

        QSortFilterProxyModel sorting1, sorting2;
        sorting1.setSortRole(Qt::UserRole);
        sorting2.setSortRole(Qt::UserRole);
        sorting1.setSourceModel(&sourceModel);
        sorting2.setSourceModel(&sourceModel);
        sorting1.sort(0, Qt::AscendingOrder);
        sorting2.sort(0, Qt::DescendingOrder);

        SourceModel source1, source2;
        source1.setModel(&sorting1);
        source2.setModel(&sorting2);

        ConcatModel model;
        QQmlListProperty<SourceModel> sources = model.sources();
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);

        model.componentComplete();
        QCOMPARE(model.rowCount(), 0);

        QAbstractItemModelTester tester(
                    &model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        ModelSignalsSpy signalsSpy(&model);

        const auto names = [this, &model] {
            const auto role = roleForName(model.roleNames(), "name");
            QStringList names;

            for (auto i = 0; i < model.rowCount(); i++)
                names << model.index(i, 0).data(role).toString();
            return names;
        };

        sourceModel.setNames({ "A", "B" });

        QCOMPARE(names(), QStringList({ "A", "B", "B", "A" }));
        QCOMPARE(signalsSpy.count(), 4);
        QCOMPARE(signalsSpy.rowsAboutToBeInsertedSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 2);

        // the next change is exposed as a regular layout change
        sourceModel.setNames({ "C", "B", "A" });

        QCOMPARE(names(), QStringList({ "A", "B", "C", "C", "B", "A" }));
        QCOMPARE(signalsSpy.count(), 6);
        QCOMPARE(signalsSpy.layoutAboutToBeChangedSpy.count(), 1);
        QCOMPARE(signalsSpy.layoutChangedSpy.count(), 1);
    }

    void uninitializedPathsWithoutHiddenRowsTest_data() {
        QTest::addColumn<QString>("change");
        QTest::addColumn<bool>("propagateResets");

        QTest::newRow("model swap") << "swap" << false;
        QTest::newRow("reset") << "reset" << false;
        QTest::newRow("reset, propagated") << "reset" << true;
    }

    // The uninitialized model-swap and model-reset paths on their own (no rows
    // hidden by an earlier layout change).
    void uninitializedPathsWithoutHiddenRowsTest() {
        QFETCH(QString, change);
        QFETCH(bool, propagateResets);

        TestModel sourceModel1(QList<QString>{ "name" });
        TestModel sourceModel2(QList<QString>{ "name" });
        TestModel replacement(QList<QPair<QString, QVariantList>>{ { "name", { "C", "D" }} });

        ConcatModel model;
        model.setPropagateResets(propagateResets);
        model.classBegin();

        QAbstractItemModelTester tester(
                    &model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QSignalSpy insertSpy(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);

        QQmlListProperty<SourceModel> sources = model.sources();
        SourceModel sm1, sm2;
        sm1.setModel(&sourceModel1);
        sm2.setModel(&sourceModel2);
        sources.append(&sources, &sm1);
        sources.append(&sources, &sm2);

        model.componentComplete();
        QCOMPARE(model.rowCount(), 0);

        if (change == "swap")
            sm2.setModel(&replacement);
        else
            sourceModel2.reset({ { "name", { "C", "D" }} });

        QCOMPARE(model.rowCount(), 2);

        if (change == "reset" && propagateResets) {
            QCOMPARE(resetSpy.count(), 1);
            QCOMPARE(insertSpy.count(), 0);
        } else {
            QCOMPARE(insertSpy.count(), 1);
            QCOMPARE(insertSpy.at(0).at(1).toInt(), 0);
            QCOMPARE(insertSpy.at(0).at(2).toInt(), 1);
        }

        auto roles = model.roleNames();
        QCOMPARE(model.data(model.index(0), roleForName(roles, "name")), "C");
        QCOMPARE(model.data(model.index(1), roleForName(roles, "name")), "D");
    }

    // Initialization triggered by a model swap of the first source must keep
    // the following sources tracked.
    void rolesAppearingWithLayoutChangeTest_data() {
        QTest::addColumn<int>("nameRole");

        // the same role id as in the other source and a different one
        QTest::newRow("same role id") << 0;
        QTest::newRow("different role id") << 7;
    }

    void rolesAppearingWithLayoutChangeTest() {
        QFETCH(int, nameRole);

        LateRolesModel sourceModel1(nameRole);
        TestModel sourceModel2(QList<QPair<QString, QVariantList>>{
            { "name", { "C", "D" }}
        });

        ConcatModel model;
        model.classBegin();

        QAbstractItemModelTester tester(
                    &model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        QQmlListProperty<SourceModel> sources = model.sources();
        SourceModel sm1, sm2;
        sm1.setModel(&sourceModel1);
        sm2.setModel(&sourceModel2);
        sources.append(&sources, &sm1);
        sources.append(&sources, &sm2);

        model.componentComplete();
        QCOMPARE(model.rowCount(), 2);

        sourceModel1.setNames({ "A", "B" });

        QCOMPARE(model.rowCount(), 4);

        const auto role = roleForName(model.roleNames(), "name");
        QCOMPARE(model.data(model.index(0), role), "A");
        QCOMPARE(model.data(model.index(1), role), "B");
        QCOMPARE(model.data(model.index(2), role), "C");
        QCOMPARE(model.data(model.index(3), role), "D");
    }

    void sourcesAfterInitializingSwapAreTrackedTest() {
        TestModel sourceModel1(QList<QString>{ "name" });
        TestModel sourceModel2(QList<QString>{ "name" });
        TestModel sourceModel3(QList<QString>{ "name" });
        TestModel replacement(QList<QPair<QString, QVariantList>>{ { "name", { "A" }} });

        ConcatModel model;
        model.classBegin();

        QAbstractItemModelTester tester(
                    &model, QAbstractItemModelTester::FailureReportingMode::QtTest);

        QQmlListProperty<SourceModel> sources = model.sources();
        SourceModel sm1, sm2, sm3;
        sm1.setModel(&sourceModel1);
        sm2.setModel(&sourceModel2);
        sm3.setModel(&sourceModel3);
        sources.append(&sources, &sm1);
        sources.append(&sources, &sm2);
        sources.append(&sources, &sm3);

        model.componentComplete();
        sm1.setModel(&replacement);
        QCOMPARE(model.rowCount(), 1);

        QSignalSpy insertSpy(&model, &QAbstractItemModel::rowsInserted);
        sourceModel2.append({ "B" });
        sourceModel3.append({ "C" });

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(insertSpy.count(), 2);

        auto roles = model.roleNames();
        QCOMPARE(model.data(model.index(1), roleForName(roles, "name")), "B");
        QCOMPARE(model.data(model.index(2), roleForName(roles, "name")), "C");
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

        TestModel other(QList<QPair<QString, QVariantList>> {
            { "id", { 4, 5 }}, { "name", { "d", "e" }}
        });

        ConcatModel model;

        SourceModel source1, source2;
        source1.setModel(&sorted);
        source2.setModel(&other);

        auto sources = model.sources();
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        model.componentComplete();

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
        QCOMPARE(model.index(0, 0).data(roleForName(model.roleNames(), "name")), "c");

        // no hint from the source
        emit sorted.layoutAboutToBeChanged();
        emit sorted.layoutChanged();
        QCOMPARE(hint(aboutToBeChangedSpy), QAbstractItemModel::NoLayoutChangeHint);
        QCOMPARE(hint(changedSpy), QAbstractItemModel::NoLayoutChangeHint);

        // changes of several sources combined
        emit sorted.layoutAboutToBeChanged({}, QAbstractItemModel::VerticalSortHint);
        emit other.layoutAboutToBeChanged({}, QAbstractItemModel::VerticalSortHint);
        emit other.layoutChanged({}, QAbstractItemModel::VerticalSortHint);
        emit sorted.layoutChanged({}, QAbstractItemModel::VerticalSortHint);
        QCOMPARE(changedSpy.count(), 3);
        QCOMPARE(hint(changedSpy), QAbstractItemModel::NoLayoutChangeHint);
    }

    // Only top-level rows of a tree model are exposed
    void nestedRowsTest()
    {
        TreeModel source({ "A", "B", "C" });
        TreeModel other({ "D" });

        ConcatModel model;

        SourceModel source1, source2;
        source1.setModel(&source);
        source2.setModel(&other);

        auto sources = model.sources();
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        model.componentComplete();

        const auto role = roleForName(model.roleNames(), "name");
        const auto names = [&model, role] {
            QStringList names;
            for (int i = 0; i < model.rowCount(); i++)
                names << model.index(i, 0).data(role).toString();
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
        QCOMPARE(names(), "ABCD");
        QCOMPARE(model.rowCount(model.index(0, 0)), 0);

        // changes of the top level are still handled
        source.insert("E", 3);
        source.rename("F", source.index(1, 0));
        QVERIFY(source.move(0, {}, 3, {}));
        source.remove(1);

        QCOMPARE(names(), "FAED");
        QCOMPARE(signalsSpy.rowsInsertedSpy.count(), 1);
        QCOMPARE(signalsSpy.dataChangedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsMovedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 1);
    }

    void movingRowsBetweenLevelsTest()
    {
        TreeModel source({ "A", "B", "C" });
        TreeModel other({ "D" });
        source.insert("E", 0, source.index(0, 0));
        source.insert("F", 1, source.index(0, 0));

        ConcatModel model;

        SourceModel source1, source2;
        source1.setModel(&source);
        source2.setModel(&other);

        auto sources = model.sources();
        sources.append(&sources, &source1);
        sources.append(&sources, &source2);
        model.componentComplete();

        const auto role = roleForName(model.roleNames(), "name");
        const auto names = [&model, role] {
            QStringList names;
            for (int i = 0; i < model.rowCount(); i++)
                names << model.index(i, 0).data(role).toString();
            return names.join("");
        };

        QAbstractItemModelTester tester(&model);

        QVERIFY(source.move(0, source.index(0, 0), 3, {}));
        QCOMPARE(names(), "ABCED");

        QVERIFY(source.move(0, source.index(0, 0), 4, {}));
        QCOMPARE(names(), "ABCEFD");

        source.insert("G", 5);
        QCOMPARE(names(), "ABCEFGD");

        source.remove(5);
        QCOMPARE(names(), "ABCEFD");

        QVERIFY(source.move(0, {}, 0, source.index(1, 0)));
        QCOMPARE(names(), "BCEFD");
    }
};

QTEST_MAIN(TestConcatModel)
#include "tst_ConcatModel.moc"
