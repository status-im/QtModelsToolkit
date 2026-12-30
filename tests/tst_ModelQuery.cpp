#include <QTest>

#include <QCoreApplication>
#include <QPointer>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QRegularExpression>
#include <QStandardItemModel>
#include <QStringListModel>

#include <qtmodelstoolkit/modelquery.h>
#include <qtmodelstoolkit/testing/listmodelwrapper.h>

using namespace qtmt;

class TestModelQuery : public QObject
{
    Q_OBJECT

private slots:
    void testIsModel()
    {
        QStringListModel model;
        QObject object;
        ModelQuery utils;

        QVERIFY(utils.isModel(QVariant::fromValue(&model)));
        QVERIFY(!utils.isModel(QVariant::fromValue(&object)));
        QVERIFY(!utils.isModel(QVariant::fromValue<QObject*>(nullptr)));
        QVERIFY(!utils.isModel({}));
        QVERIFY(!utils.isModel("model"));
        QVERIFY(!utils.isModel(QVariantList { 1, 2 }));
    }

    void testRoles()
    {
        QStandardItemModel model;
        model.setItemRoleNames({{ Qt::UserRole, "name" },
                                { Qt::UserRole + 1, "balance" }});

        ModelQuery utils;

        auto names = utils.roleNames(&model);
        names.sort();
        QCOMPARE(names, QStringList({ "balance", "name" }));
        QCOMPARE(utils.roleNames(nullptr), QStringList());

        QCOMPARE(utils.roleByName(&model, "name"), int(Qt::UserRole));
        QCOMPARE(utils.roleByName(&model, "balance"), Qt::UserRole + 1);
        QCOMPARE(utils.roleByName(&model, "notExisting"), -1);
        QCOMPARE(utils.roleByName(nullptr, "name"), -1);
    }

    void testGet()
    {
        QQmlEngine engine;

        ListModelWrapper model(engine, R"([
            { name: "A", balance: 1 },
            { name: "B", balance: 2 }
        ])");

        ModelQuery utils;

        QCOMPARE(utils.get(model, 1), QVariantMap({{ "name", "B" }, { "balance", 2 }}));
        QCOMPARE(utils.get(model, 1, "name"), "B");
        QCOMPARE(utils.get(model, 1, "balance"), 2);

        QCOMPARE(utils.get(nullptr, 0), QVariantMap());
        QVERIFY(!utils.get(nullptr, 0, "name").isValid());
        QVERIFY(!utils.get(model, 0, "notExisting").isValid());

        for (int row : { -1, 2 }) {
            QVERIFY(!utils.get(model, row, "name").isValid());
            QVERIFY(!utils.get(model, row).value("name").isValid());
        }
    }

    void testPersistentIndex()
    {
        QStringListModel model({ "A", "B" });
        ModelQuery utils;

        const auto index = utils.persistentIndex(&model, 1);
        QCOMPARE(index.row(), 1);

        model.insertRows(0, 1);
        QCOMPARE(index.row(), 2);
        QCOMPARE(index.data(), "B");

        QVERIFY(!utils.persistentIndex(&model, 3).isValid());
        QVERIFY(!utils.persistentIndex(nullptr, 0).isValid());
    }

    void testIndexOf()
    {
        QQmlEngine engine;

        ListModelWrapper model(engine, R"([
            { name: "A", balance: 1, valid: true },
            { name: "B", balance: 2, valid: false },
            { name: "B", balance: 3, valid: false },
            { name: "C", balance: 4, valid: false }
        ])");

        ModelQuery utils;

        QCOMPARE(utils.indexOf(nullptr, "name", "A"), -1);
        QCOMPARE(utils.indexOf(model, "notExisting", "A"), -1);

        QCOMPARE(utils.indexOf(model, "name", "A"), 0);
        QCOMPARE(utils.indexOf(model, "name", "B"), 1);
        QCOMPARE(utils.indexOf(model, "name", "C"), 3);
        QCOMPARE(utils.indexOf(model, "name", "D"), -1);

        QCOMPARE(utils.indexOf(model, "valid", true), 0);
        QCOMPARE(utils.indexOf(model, "valid", false), 1);
        QCOMPARE(utils.indexOf(model, "valid", "true"), 0);
        QCOMPARE(utils.indexOf(model, "valid", "false"), 1);
        QCOMPARE(utils.indexOf(model, "valid", 1), 0);
        QCOMPARE(utils.indexOf(model, "valid", 0), 1);

        QCOMPARE(utils.indexOf(model, "balance", 1), 0);
        QCOMPARE(utils.indexOf(model, "balance", 2), 1);
        QCOMPARE(utils.indexOf(model, "balance", 3), 2);
        QCOMPARE(utils.indexOf(model, "balance", 4), 3);
        QCOMPARE(utils.indexOf(model, "balance", "4"), 3);
    }

    void testContains()
    {
        QQmlEngine engine;

        ListModelWrapper model(engine, R"([
            { name: "Abc", balance: 1, valid: true },
            { name: "", balance: 2, valid: true }
        ])");

        ModelQuery utils;

        QVERIFY(!utils.contains(nullptr, "name", "Abc"));
        QVERIFY(!utils.contains(model, "notExisting", "Abc"));

        QVERIFY(utils.contains(model, "name", "Abc"));
        QVERIFY(utils.contains(model, "name", ""));
        QVERIFY(!utils.contains(model, "name", "Ab"));

        QVERIFY(!utils.contains(model, "name", "aBC"));
        QVERIFY(!utils.contains(model, "name", "aBC", Qt::CaseSensitive));
        QVERIFY(utils.contains(model, "name", "aBC", Qt::CaseInsensitive));

        QVERIFY(utils.contains(model, "balance", 2));
        QVERIFY(utils.contains(model, "balance", "2"));
        QVERIFY(!utils.contains(model, "balance", 3));
        QVERIFY(!utils.contains(model, "balance", ""));

        QVERIFY(utils.contains(model, "valid", true));
        QVERIFY(utils.contains(model, "valid", "true"));
        QVERIFY(utils.contains(model, "valid", 1));
        QVERIFY(!utils.contains(model, "valid", false));

        ListModelWrapper emptyModel(engine);
        QVERIFY(!utils.contains(emptyModel, "name", "Abc"));
    }

    void testContainsNotConvertibleToString()
    {
        QObject object, otherObject;

        QStandardItemModel model;
        model.setItemRoleNames({{ Qt::UserRole, "object" },
                                { Qt::UserRole + 1, "name" },
                                { Qt::UserRole + 2, "missing" }});

        auto item = new QStandardItem;
        item->setData(QVariant::fromValue(&object), Qt::UserRole);
        item->setData("", Qt::UserRole + 1);
        model.appendRow(item);

        ModelQuery utils;

        QVERIFY(utils.contains(&model, "object", QVariant::fromValue(&object)));
        QVERIFY(!utils.contains(&model, "object", QVariant::fromValue(&otherObject)));
        QVERIFY(!utils.contains(&model, "object", ""));

        QVERIFY(utils.contains(&model, "name", ""));
        QVERIFY(!utils.contains(&model, "name", QVariant()));
        QVERIFY(!utils.contains(&model, "name", QVariant::fromValue(nullptr)));
        QVERIFY(!utils.contains(&model, "name", QVariant::fromValue(&object)));
        QVERIFY(!utils.contains(&model, "name", QVariantMap {{ "a", 1 }}));

        QVERIFY(!utils.contains(&model, "missing", ""));
    }

    void testGetDoesNotHandSubmodelToJsGc()
    {
        QQmlEngine engine;

        ListModelWrapper model(engine, R"([
            { name: "A", balances: [ { chainId: 1 }, { chainId: 2 } ] }
        ])");

        ModelQuery utils;

        // The submodel wrapper is cached, so the direct call returns the same
        // object the JS call below returns.
        QPointer<QObject> subModel = utils.get(model, 0, "balances").value<QObject *>();
        QVERIFY(subModel);

        // Fetch through the JS engine: a QVariant(QObject*) returned from a
        // Q_INVOKABLE is handed to the JS GC unless ownership is pinned.
        engine.rootContext()->setContextProperty("modelQuery", &utils);
        engine.rootContext()->setContextProperty("sourceModel", model.model());
        QQmlExpression expression(engine.rootContext(), nullptr,
                                  QStringLiteral("modelQuery.get(sourceModel, 0, 'balances')"));
        QVERIFY(!expression.evaluate().isNull());

        QCOMPARE(QQmlEngine::objectOwnership(subModel), QQmlEngine::CppOwnership);

        // The source model owns the submodel; a GC pass must not delete it.
        engine.collectGarbage();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(subModel);
    }

    void testGetRespectsExplicitJsOwnershipAndWarns()
    {
        QQmlEngine engine;

        ListModelWrapper model(engine, R"([
            { name: "A", balances: [ { chainId: 1 } ] }
        ])");

        ModelQuery utils;

        QObject *subModel = utils.get(model, 0, "balances").value<QObject *>();
        QVERIFY(subModel);
        QQmlEngine::setObjectOwnership(subModel, QQmlEngine::JavaScriptOwnership);

        engine.rootContext()->setContextProperty("modelQuery", &utils);
        engine.rootContext()->setContextProperty("sourceModel", model.model());
        QQmlExpression expression(engine.rootContext(), nullptr,
                                  QStringLiteral("modelQuery.get(sourceModel, 0, 'balances')"));

        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression(QStringLiteral("ModelQuery::get:.*JS-owned")));
        QVERIFY(!expression.evaluate().isNull());

        QCOMPARE(QQmlEngine::objectOwnership(subModel), QQmlEngine::JavaScriptOwnership);
    }

    void testGetDoesNotWarnAboutJsOwnedObjectWithParent()
    {
        QStandardItemModel model;
        model.setItemRoleNames({{ Qt::UserRole, "object" }});

        QObject object;
        auto child = new QObject(&object);
        QQmlEngine::setObjectOwnership(child, QQmlEngine::JavaScriptOwnership);

        auto item = new QStandardItem;
        item->setData(QVariant::fromValue(child), Qt::UserRole);
        model.appendRow(item);

        ModelQuery utils;

        QTest::failOnWarning();
        QCOMPARE(utils.get(&model, 0, "object").value<QObject*>(), child);
        QCOMPARE(QQmlEngine::objectOwnership(child), QQmlEngine::JavaScriptOwnership);
    }
};

QTEST_MAIN(TestModelQuery)
#include "tst_ModelQuery.moc"
