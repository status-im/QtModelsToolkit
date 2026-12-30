#include <QSignalSpy>
#include <QTest>

#include <QJsonArray>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlPropertyMap>
#include <QRegularExpression>
#include <QStandardItemModel>

#include <algorithm>
#include <memory>

#include <qtmodelstoolkit/objectproxymodel.h>

#include <qtmodelstoolkit/testing/listmodelwrapper.h>
#include <qtmodelstoolkit/testing/testmodel.h>
#include <qtmodelstoolkit/testing/modelsignalsspy.h>
#include <qtmodelstoolkit/testing/modeltestutils.h>
#include <qtmodelstoolkit/testing/testmodel.h>
#include <qtmodelstoolkit/testing/treemodel.h>

using namespace qtmt;

namespace {

// Counts its living instances, to detect objects holding it being leaked.
struct InstanceCounter {
    static inline int instances = 0;

    InstanceCounter() { instances++; }
    InstanceCounter(const InstanceCounter&) { instances++; }
    ~InstanceCounter() { instances--; }

    bool operator==(const InstanceCounter&) const { return true; }
};

} // unnamed namespace

Q_DECLARE_METATYPE(InstanceCounter)

// Type with meta-object differing between instances.
class VaryingObject : public QQmlPropertyMap
{
    Q_OBJECT

public:
    explicit VaryingObject(QObject* parent = nullptr)
        : QQmlPropertyMap(this, parent)
    {
        static int instances = 0;
        const int id = instances++;

        for (int i = 0; i < id % 3; i++)
            insert(QStringLiteral("padding%1").arg(i), -1);

        insert(QStringLiteral("extraValue"), 100);
        insert(QStringLiteral("otherValue"), 200);
    }
};

class TestObjectProxyModel: public QObject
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
    void basicTest() {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);

        auto delegateData = R"(
            import QtQml 2.15
            QtObject {
                readonly property int count: model.balances.count
                readonly property QtObject proxyObject: this
            }
        )";

        delegate.setData(delegateData, QUrl());

        ObjectProxyModel model;

        auto source = R"([
            { balances: [ { balance: 4 } ], name: "name 1" },
            { balances: [ { balance: 4 }, {balance: 43} ], name: "name 2" },
            { balances: [], name: "name 3" }
        ])";

        ListModelWrapper sourceModel(engine, source);

        QSignalSpy sourceModelChangedSpy(
                    &model, &ObjectProxyModel::sourceModelChanged);
        QSignalSpy delegateChangedSpy(
                    &model, &ObjectProxyModel::delegateChanged);
        QSignalSpy expectedRolesChangedSpy(
                    &model, &ObjectProxyModel::expectedRolesChanged);
        QSignalSpy exposedRolesChangedSpy(
                    &model, &ObjectProxyModel::exposedRolesChanged);

        model.setSourceModel(sourceModel);
        model.setDelegate(&delegate);
        model.setExpectedRoles(QStringList({ QStringLiteral("balances") }));
        model.setExposedRoles({ QStringLiteral("proxyObject"),
                                QStringLiteral("count")});

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(delegateChangedSpy.count(), 1);
        QCOMPARE(expectedRolesChangedSpy.count(), 1);

        QCOMPARE(model.sourceModel(), sourceModel);
        QCOMPARE(model.delegate(), &delegate);
        QCOMPARE(model.expectedRoles(), QStringList({ QStringLiteral("balances") }));
        QCOMPARE(model.exposedRoles(), QStringList({ QStringLiteral("proxyObject"),
                                                     QStringLiteral("count") }));

        QCOMPARE(model.rowCount(), 3);

        QCOMPARE(model.data(model.index(0, 0), sourceModel.role("name")), "name 1");
        QVERIFY(model.data(model.index(0, 0),
                           sourceModel.role("balances")).isValid());

        auto roles = model.roleNames();

        auto object = model.data(model.index(0, 0),
                                 roleForName(roles, "proxyObject")).value<QObject*>();
        QVERIFY(object);
        QCOMPARE(object->property("count"), 1);
        QCOMPARE(QQmlEngine::objectOwnership(object),
                 QQmlEngine::CppOwnership);
    }

    void submodelTypeTest() {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);

        auto delegateData = R"(
            import QtQml 2.15
            QtObject {
                property var count: model.balances.count
            }
        )";

        delegate.setData(delegateData, QUrl());

        ObjectProxyModel model;

        auto source = R"([
            { balances: [ { balance: 4 } ], name: "name 1" }
        ])";

        ListModelWrapper sourceModel(engine, source);
        model.setSourceModel(sourceModel);
        model.setDelegate(&delegate);
        model.setExpectedRoles({ QStringLiteral("balances") });

        QCOMPARE(model.rowCount(), 1);

        QVariant balances1 = model.data(model.index(0, 0),
                                       sourceModel.role("balances"));
        QVERIFY(balances1.isValid());

        QVariant balances2 = model.data(model.index(0, 0),
                                       sourceModel.role("balances"));
        QVERIFY(balances2.isValid());

        // ObjectProxyModel may create proxy objects on demand, then first
        // call to data(...) returns freshly created object, the next calls
        // related to the same row should return cached object. It's important
        // to have QVariant type identical in both cases. E.g. returning raw
        // pointer in first call and pointer wrapped into QPointer in the next
        // one leads to problems in UI components in some scenarios even if
        // those QVariant types are automatically convertible.
        QCOMPARE(balances2.typeId(), balances1.typeId());

        // Check if the same instance is returned.
        QCOMPARE(balances2.value<QObject*>(), balances1.value<QObject*>());
    }

    void signalsDisconnectionTest() {
        struct Model : public QIdentityProxyModel
        {
            using QObject::receivers;
        };

        Model sourceModel1, sourceModel2;
        ObjectProxyModel model;

        auto signal = SIGNAL(dataChanged(const QModelIndex&,
                                         const QModelIndex&,
                                         const QVector<int>));

        model.setSourceModel(&sourceModel1);
        QVERIFY(sourceModel1.receivers(signal) > 0);

        model.setSourceModel(nullptr);
        QVERIFY(sourceModel1.receivers(signal) == 0);

        model.setSourceModel(&sourceModel1);
        QVERIFY(sourceModel1.receivers(signal) > 0);

        model.setSourceModel(&sourceModel2);
        QVERIFY(sourceModel1.receivers(signal) == 0);
    }

    void deletingDelegateTest() {
        QQmlEngine engine;
        auto delegate = std::make_unique<QQmlComponent>(&engine);

        delegate->setData(QByteArrayLiteral(R"(
            import QtQml 2.15

            QtObject {
                property var sub: model.balances
            }
        )"), QUrl());

        ObjectProxyModel model;
        ListModelWrapper sourceModel(engine, QJsonArray {
            QJsonObject {{ "balances", 11 }, { "name", "name 1" }},
            QJsonObject {{ "balances", 12 }, { "name", "name 2" }},
            QJsonObject {{ "balances", 123}, { "name", "name 3" }}
        });

        model.setSourceModel(sourceModel);
        model.setDelegate(delegate.get());
        model.setExpectedRoles({ QStringLiteral("balances") });

        QSignalSpy delegateChangedSpy(&model,
                                      &ObjectProxyModel::delegateChanged);
        QSignalSpy dataChangedSpy(
                    &model, &ObjectProxyModel::dataChanged);

        delegate.reset();

        QCOMPARE(delegateChangedSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 0);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0),
                            sourceModel.role("balances")), 11);
    }

    void deletingSourceModelTest() {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);

        delegate.setData(QByteArrayLiteral(R"(
            import QtQml 2.15

            QtObject {
                property var sub: model.balances
            }
        )"), QUrl());

        ObjectProxyModel model;

        auto sourceModel = std::make_unique<ListModelWrapper>(engine,
            QJsonArray {
                QJsonObject {{ "balances", 11 }, { "name", "name 1" }},
                QJsonObject {{ "balances", 12 }, { "name", "name 2" }},
                QJsonObject {{ "balances", 123}, { "name", "name 3" }}
            }
        );

        model.setSourceModel(sourceModel->model());
        model.setDelegate(&delegate);
        model.setExpectedRoles({ QStringLiteral("balances") });

        sourceModel.reset();

        QCOMPARE(model.rowCount(), 0);

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(".*"));
        QCOMPARE(model.data(model.index(0, 0), 0), {});
    }

    void settingUndefinedExposedRoleNameTest() {
        QQmlEngine engine;
        auto delegate = std::make_unique<QQmlComponent>(&engine);

        delegate->setData(QByteArrayLiteral(R"(
            import QtQml 2.15

            QtObject {
                property var sub: model.balances
            }
        )"), QUrl());

        ObjectProxyModel model;
        ListModelWrapper sourceModel(engine, QJsonArray {
            QJsonObject {{ "balances", 11 }, { "name", "name 1" }},
            QJsonObject {{ "balances", 12 }, { "name", "name 2" }},
            QJsonObject {{ "balances", 123}, { "name", "name 3" }}
        });

        model.setSourceModel(sourceModel);
        model.setDelegate(delegate.get());

        const auto expRoleName = QStringLiteral("undefined");
        QTest::ignoreMessage(QtWarningMsg,
                             QStringLiteral("ObjectProxyModel: expected role \"%1\" not found!")
                             .arg(expRoleName).toLatin1());

        model.setExpectedRoles({ expRoleName });

        QCOMPARE(model.rowCount(), 3);
    }

    void addingNewRoleToTopLevelModelTest() {
        QQmlEngine engine;
        auto delegate = std::make_unique<QQmlComponent>(&engine);

        delegate->setData(QByteArrayLiteral(R"(
            import QtQml.Models 2.15

            ListModel {
                property int extraValue: model.balances.count
            }
        )"), QUrl());

        ObjectProxyModel model;

        ListModelWrapper sourceModel(engine, R"([
            { "balances": [], "name": "name 1" },
            { "balances": [ { balance: 1 } ], "name": "name 2" },
            { "balances": [], "name": "name 3" }
        ])");

        model.setSourceModel(sourceModel);
        model.setDelegate(delegate.get());

        model.setExpectedRoles({ QStringLiteral("balances") });
        model.setExposedRoles({ QStringLiteral("extraValue") });

        ListModelWrapper expected(engine, R"([
            { "balances": [], "name": "name 1", "extraValue": 0 },
            { "balances": [{ balance: 1 }], "name": "name 2", "extraValue": 1 },
            { "balances": [], "name": "name 3", "extraValue": 0 }
        ])");

        QCOMPARE(model.rowCount(), 3);

        auto roles = model.roleNames();
        QCOMPARE(roles.size(), 3);
        QVERIFY(isSame(&model, expected));

        ModelSignalsSpy signalsSpy(&model);

        QObject* proxy = model.proxyObject(0);
        proxy->setProperty("extraValue", 42);

        ListModelWrapper expected2(engine, R"([
            { "balances": [], "name": "name 1", "extraValue": 42 },
            { "balances": [{ balance: 1 }], "name": "name 2", "extraValue": 1 },
            { "balances": [], "name": "name 3", "extraValue": 0 }
        ])");

        // dataChanged signal emission is scheduled to event loop, not called
        // immediately
        QCOMPARE(signalsSpy.count(), 0);

        QVERIFY(QTest::qWaitFor([&signalsSpy]() {
           return signalsSpy.count() == 1;
        }));

        QCOMPARE(signalsSpy.count(), 1);
        QCOMPARE(signalsSpy.dataChangedSpy.count(), 1);

        QCOMPARE(signalsSpy.dataChangedSpy.at(0).at(0), model.index(0, 0));
        QCOMPARE(signalsSpy.dataChangedSpy.at(0).at(1), model.index(0, 0));

        QVector<int> expectedChangedRoles = { roleForName(roles, "extraValue") };
        QCOMPARE(signalsSpy.dataChangedSpy.at(0).at(2).value<QVector<int>>(),
                 expectedChangedRoles);

        QVERIFY(isSame(&model, expected2));
    }

    void additionalRoleDataChangedWhenEmptyTest() {
        QQmlEngine engine;
        auto delegate = std::make_unique<QQmlComponent>(&engine);

        delegate->setData(QByteArrayLiteral(R"(
            import QtQml.Models 2.15

            ListModel {
                property int extraValue: 0
            }
        )"), QUrl());

        ListModelWrapper sourceModel(engine, R"([
            { "balances": [], "name": "name 1" }
        ])");

        ObjectProxyModel model;
        model.setSourceModel(sourceModel);
        model.setDelegate(delegate.get());
        model.setExpectedRoles({ QStringLiteral("balances") });
        model.setExposedRoles({ QStringLiteral("extraValue") });

        QCOMPARE(model.rowCount(), 1);

        auto roles = model.roleNames();
        QCOMPARE(roles.size(), 3);

        ModelSignalsSpy signalsSpy(&model);

        QObject* proxy = model.proxyObject(0);

        // dataChanged signal emission is scheduled to event loop, not called
        // immediately. In the meantime the source may be cleared and then no
        // dataChanged event should be emited.
        proxy->setProperty("extraValue", 42);

        sourceModel.remove(0);

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.rowsAboutToBeRemovedSpy.count(), 1);
        QCOMPARE(signalsSpy.rowsRemovedSpy.count(), 1);

        QEventLoop().processEvents();
        QCOMPARE(signalsSpy.count(), 3);
        QCOMPARE(signalsSpy.headerDataChangedSpy.count(), 1);
    }

    void modelResetWhenRoleChangedTest() {
        QQmlEngine engine;
        auto delegateWithRole = std::make_unique<QQmlComponent>(&engine);

        delegateWithRole->setData(QByteArrayLiteral(R"(
            import QtQml.Models 2.15

            ListModel {
                property int extraValue: 0
            }
        )"), QUrl());

        auto delegateNoRole = std::make_unique<QQmlComponent>(&engine);

        delegateNoRole->setData(QByteArrayLiteral(R"(
            import QtQml.Models 2.15

            ListModel {}
        )"), QUrl());

        ListModelWrapper sourceModel(engine, R"([
            { "balances": [], "name": "name 1" }
        ])");

        // 1. set source
        // 2. set delegate model
        // 3. set expected role names
        // 4. set exposed role names
        {
            ObjectProxyModel model;

            ModelSignalsSpy signalsSpy(&model);

            model.setSourceModel(sourceModel);

            QCOMPARE(signalsSpy.count(), 2);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 1);
            QCOMPARE(model.roleNames().count(), 2);

            model.setDelegate(delegateWithRole.get());

            QCOMPARE(signalsSpy.count(), 2);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 1);
            QCOMPARE(model.roleNames().count(), 2);

            model.setExpectedRoles({ QStringLiteral("balances") });

            QCOMPARE(signalsSpy.count(), 4);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 2);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 2);
            QCOMPARE(model.roleNames().count(), 2);


            model.setExposedRoles({ QStringLiteral("extraValue") });

            QCOMPARE(signalsSpy.count(), 6);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 3);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 3);
            QCOMPARE(model.roleNames().count(), 3);
        }

        // 1. set delegate model
        // 2. set source
        // 3. set submodel role name
        // 4. set exposed role names
        {
            ObjectProxyModel model;

            ModelSignalsSpy signalsSpy(&model);

            model.setDelegate(delegateWithRole.get());

            QCOMPARE(signalsSpy.count(), 0);
            QCOMPARE(model.roleNames().count(), 0);

            model.setSourceModel(sourceModel);

            QCOMPARE(signalsSpy.count(), 2);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 1);
            QCOMPARE(model.roleNames().count(), 2);

            model.setExpectedRoles({ QStringLiteral("balances") });

            QCOMPARE(signalsSpy.count(), 4);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 2);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 2);
            QCOMPARE(model.roleNames().count(), 2);

            model.setExposedRoles({ QStringLiteral("extraValue") });

            QCOMPARE(signalsSpy.count(), 6);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 3);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 3);
            QCOMPARE(model.roleNames().count(), 3);
        }

        // 1. set submodel role name
        // 1. set expected role name
        // 2. set delegate model
        // 3. set source
        {
            ObjectProxyModel model;

            ModelSignalsSpy signalsSpy(&model);

            model.setExpectedRoles({ QStringLiteral("balances") });
            model.setExposedRoles({ QStringLiteral("extraValue") });

            model.setDelegate(delegateWithRole.get());

            QCOMPARE(signalsSpy.count(), 0);
            QCOMPARE(model.roleNames().count(), 0);

            model.setSourceModel(sourceModel);

            QCOMPARE(signalsSpy.count(), 2);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 1);
            QCOMPARE(model.roleNames().count(), 3);
        }

        // 1. set source
        // 2. set delegate model (no extra roles)
        // 3. set submodel role name
        {
            ObjectProxyModel model;

            ModelSignalsSpy signalsSpy(&model);

            model.setSourceModel(sourceModel);

            QCOMPARE(signalsSpy.count(), 2);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 1);
            QCOMPARE(model.roleNames().count(), 2);

            model.setDelegate(delegateNoRole.get());

            QCOMPARE(signalsSpy.count(), 2);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 1);
            QCOMPARE(model.roleNames().count(), 2);

            model.setExpectedRoles({ QStringLiteral("balances") });

            QCOMPARE(signalsSpy.count(), 4);
            QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 2);
            QCOMPARE(signalsSpy.modelResetSpy.count(), 2);
            QCOMPARE(model.roleNames().count(), 2);
        }
    }

    void sourceModelResetTest() {
        class IdentityModel : public QIdentityProxyModel {};

        QQmlEngine engine;
        auto delegate = std::make_unique<QQmlComponent>(&engine);

        delegate->setData(QByteArrayLiteral(R"(
            import QtQml.Models 2.15

            ListModel {
                property int extraValueRole: 0
            }
        )"), QUrl());

        ListModelWrapper sourceModel1(engine, R"([
            { "balances": [], "name": "name 1" }
        ])");

        ListModelWrapper sourceModel2(engine, R"([
            { "key": "1", "balances": [], "name": "name 1", "color": "red" }
        ])");

        IdentityModel identity;
        identity.setSourceModel(sourceModel1);

        ObjectProxyModel model;
        model.setSourceModel(&identity);
        model.setDelegate(delegate.get());
        model.setExpectedRoles({ QStringLiteral("balances") });
        model.setExposedRoles({ QStringLiteral("extraValue") });

        QCOMPARE(model.rowCount(), 1);
        auto roles = model.roleNames();
        QCOMPARE(roles.size(), 3);

        ModelSignalsSpy signalsSpy(&model);

        identity.setSourceModel(sourceModel2);

        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.modelAboutToBeResetSpy.count(), 1);
        QCOMPARE(signalsSpy.modelResetSpy.count(), 1);

        QCOMPARE(model.rowCount(), 1);
        roles = model.roleNames();
        QCOMPARE(roles.size(), 5);
    }

    void sourceModelLateRolesInitTest() {
        QQmlEngine engine;
        auto delegate = std::make_unique<QQmlComponent>(&engine);

        delegate->setData(QByteArrayLiteral(R"(
            import QtQml.Models 2.15

            ListModel {
                property int extraValue: 0
            }
        )"), QUrl());

        ListModelWrapper sourceModel(engine, R"([])");

        ObjectProxyModel model;
        model.setSourceModel(sourceModel);
        model.setDelegate(delegate.get());
        model.setExpectedRoles({ QStringLiteral("balances") });
        model.setExposedRoles({ QStringLiteral("extraValue") });

        QCOMPARE(model.rowCount(), 0);
        auto roles = model.roleNames();
        QCOMPARE(roles.size(), 0);

        ModelSignalsSpy signalsSpy(&model);

        sourceModel.append(QJsonArray {
            QJsonObject {{ "name", "D"}, { "balances", "d1" }},
            QJsonObject {{ "name", "D"}, { "balances", "d2" }}
        });

        QCOMPARE(model.rowCount(), 2);
        roles = model.roleNames();
        QCOMPARE(roles.size(), 3);
    }

    void changingSourceModelTest() {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);

        auto delegateData = R"(
            import QtQml 2.15
            QtObject {
                readonly property int count: model.balances.count
            }
        )";

        delegate.setData(delegateData, QUrl());

        ObjectProxyModel model;

        auto source1 = R"([
            { balances: [ { balance: 4 } ], name: "name 1" },
            { balances: [ { balance: 4 }, {balance: 43} ], name: "name 2" }
        ])";

        auto source2 = R"([
            { id: 4, balances: [ { balance: 4 } ], name: "name 1", color: "red" }
        ])";

        ListModelWrapper sourceModel1(engine, source1);
        ListModelWrapper sourceModel2(engine, source2);

        model.setSourceModel(sourceModel1);
        model.setDelegate(&delegate);
        model.setExpectedRoles(QStringList({ QStringLiteral("balances") }));
        model.setExposedRoles({ QStringLiteral("count")});

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.roleNames().size(), 3);

        QSignalSpy sourceModelChangedSpy(
                    &model, &ObjectProxyModel::sourceModelChanged);

        model.setSourceModel(sourceModel2);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.roleNames().size(), 5);

        model.setSourceModel(nullptr);

        QCOMPARE(sourceModelChangedSpy.count(), 2);
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames().size(), 0);
    }

    void sourceModelDataChangeTest() {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);

        auto delegateData = R"(
            import QtQml 2.15
            QtObject {
                readonly property int doubledBalance: model.balance * 2
            }
        )";

        delegate.setData(delegateData, QUrl());

        ObjectProxyModel model;

        auto source = R"([
            { balance: 4 },
            { balance: 10 }
        ])";

        ListModelWrapper sourceModel(engine, source);

        model.setSourceModel(sourceModel);
        model.setDelegate(&delegate);

        model.setExpectedRoles(QStringList({ QStringLiteral("balance") }));
        model.setExposedRoles({ QStringLiteral("doubledBalance")});

        ModelSignalsSpy signalsSpy(&model);

        sourceModel.setProperty(0, "balance", 42);
        sourceModel.setProperty(1, "balance", 0);

        {
            ListModelWrapper expected(engine, R"([
                { balance: 42, doubledBalance: 84 },
                { balance: 0, doubledBalance: 0 }
            ])");

            QVERIFY(isSame(&model, expected));
            QCOMPARE(signalsSpy.count(), 2);
            QCOMPARE(signalsSpy.dataChangedSpy.count(), 2);
        }

        QEventLoop().processEvents();
        QCOMPARE(signalsSpy.count(), 2);
        QCOMPARE(signalsSpy.dataChangedSpy.count(), 2);

        sourceModel.setProperty(0, "balance", 1);
        sourceModel.setProperty(1, "balance", 2);

        {
            ListModelWrapper expected(engine, R"([
                { balance: 1, doubledBalance: 2 },
                { balance: 2, doubledBalance: 4 }
            ])");

            QVERIFY(isSame(&model, expected));
            QCOMPARE(signalsSpy.count(), 4);
            QCOMPARE(signalsSpy.dataChangedSpy.count(), 4);
        }

        QEventLoop().processEvents();
        QCOMPARE(signalsSpy.count(), 5);
        QCOMPARE(signalsSpy.dataChangedSpy.count(), 5);
    }

    void rowDataTypeTest_data() {
        QTest::addColumn<QByteArray>("role");
        QTest::addColumn<bool>("propertyMap");

        QTest::newRow("regular") << QByteArray("balance") << false;
        QTest::newRow("id") << QByteArray("id") << false;
        QTest::newRow("upper case") << QByteArray("Balance") << true;
        QTest::newRow("keyword") << QByteArray("default") << true;
        QTest::newRow("not identifier") << QByteArray("my-role") << true;
    }

    void rowDataTypeTest() {
        QFETCH(QByteArray, role);
        QFETCH(bool, propertyMap);

        QQmlEngine engine;
        QQmlComponent delegate(&engine);
        delegate.setData(R"(
            import QtQml 2.15
            QtObject {
                readonly property var value: model[")" + role + R"("]
                readonly property int row: model.index
                readonly property QtObject rowData: model
            }
        )", QUrl());

        QObject first, second;
        QStandardItemModel source;
        source.setItemRoleNames({{ Qt::UserRole, role }});

        for (int i = 0; i < 2; i++) {
            source.appendRow(new QStandardItem);
            source.setData(source.index(i, 0), QVariant::fromValue(&first), Qt::UserRole);
        }

        ObjectProxyModel model;
        model.setSourceModel(&source);
        model.setDelegate(&delegate);
        model.setExpectedRoles({ QString::fromUtf8(role) });
        model.setExposedRoles({ QStringLiteral("value") });

        auto proxy = model.proxyObject(1);
        QVERIFY(proxy);
        auto rowData = proxy->property("rowData").value<QObject*>();
        QCOMPARE(qobject_cast<QQmlPropertyMap*>(rowData) != nullptr, propertyMap);
        QCOMPARE(proxy->property("value").value<QObject*>(), &first);
        QCOMPARE(proxy->property("row").toInt(), 1);

        QSignalSpy spy(proxy, SIGNAL(valueChanged()));

        // the same object reported as changed must not re-trigger bindings
        emit source.dataChanged(source.index(1, 0), source.index(1, 0));
        QCOMPARE(spy.count(), 0);

        source.setData(source.index(1, 0), QVariant::fromValue(&second), Qt::UserRole);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(proxy->property("value").value<QObject*>(), &second);

        source.removeRow(0);
        QCOMPARE(proxy->property("row").toInt(), 0);
    }

    void sourceModelDataChangeRolesTest() {
        struct SourceModel : QStandardItemModel {
            using QStandardItemModel::QStandardItemModel;

            QVariant data(const QModelIndex& index, int role) const override {
                requestedRoles << role;
                return QStandardItemModel::data(index, role);
            }

            mutable QVector<int> requestedRoles;
        };

        enum { NameRole = Qt::UserRole, BalanceRole, OtherRole };

        QQmlEngine engine;
        QQmlComponent delegate(&engine);
        delegate.setData(R"(
            import QtQml 2.15
            QtObject {
                readonly property string label: model.name + " " + model.balance
            }
        )", QUrl());

        SourceModel source;
        source.setItemRoleNames({{ NameRole, "name" }, { BalanceRole, "balance" },
                                 { OtherRole, "other" }});

        auto item = new QStandardItem;
        item->setData("a", NameRole);
        item->setData(1, BalanceRole);
        source.appendRow(item);

        ObjectProxyModel model;
        model.setSourceModel(&source);
        model.setDelegate(&delegate);
        model.setExpectedRoles({ QStringLiteral("name"), QStringLiteral("balance") });
        model.setExposedRoles({ QStringLiteral("label") });

        auto proxy = model.proxyObject(0);
        QVERIFY(proxy);
        QCOMPARE(proxy->property("label").toString(), QStringLiteral("a 1"));

        const auto index = source.index(0, 0);

        // only the changed role is fetched
        source.requestedRoles.clear();
        emit source.dataChanged(index, index, { BalanceRole });
        QCOMPARE(source.requestedRoles, QVector<int>{ BalanceRole });

        // change of not expected role is ignored
        source.requestedRoles.clear();
        emit source.dataChanged(index, index, { OtherRole });
        QVERIFY(source.requestedRoles.isEmpty());

        // no roles specified, all expected roles are fetched
        source.requestedRoles.clear();
        emit source.dataChanged(index, index);
        std::sort(source.requestedRoles.begin(), source.requestedRoles.end());
        QCOMPARE(source.requestedRoles, (QVector<int>{ NameRole, BalanceRole }));

        item->setData(2, BalanceRole);
        QCOMPARE(proxy->property("label").toString(), QStringLiteral("a 2"));
    }

    void exposedRoleChangeRangeTest() {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);
        delegate.setData(R"(
            import QtQml 2.15
            QtObject {
                property int extraValue: 0
            }
        )", QUrl());

        ListModelWrapper sourceModel(engine, R"([
            { "name": "0" }, { "name": "1" }, { "name": "2" },
            { "name": "3" }, { "name": "4" }
        ])");

        ObjectProxyModel model;
        model.setSourceModel(sourceModel);
        model.setDelegate(&delegate);
        model.setExposedRoles({ QStringLiteral("extraValue") });

        for (int i = 0; i < model.rowCount(); i++)
            QVERIFY(model.proxyObject(i));

        QSignalSpy spy(&model, &ObjectProxyModel::dataChanged);

        // single row
        model.proxyObject(2)->setProperty("extraValue", 1);
        QCOMPARE(spy.count(), 0);
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0), model.index(2, 0));
        QCOMPARE(spy.at(0).at(1), model.index(2, 0));
        QCOMPARE(spy.at(0).at(2).value<QVector<int>>(),
                 QVector<int>{ roleForName(model.roleNames(), "extraValue") });

        // multiple rows, single signal covering all of them
        spy.clear();
        model.proxyObject(3)->setProperty("extraValue", 1);
        model.proxyObject(1)->setProperty("extraValue", 1);
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0), model.index(1, 0));
        QCOMPARE(spy.at(0).at(1), model.index(3, 0));

        // position at the time of emission is used
        spy.clear();
        model.proxyObject(4)->setProperty("extraValue", 1);
        sourceModel.remove(0);
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0), model.index(3, 0));
        QCOMPARE(spy.at(0).at(1), model.index(3, 0));

        // changed row removed before emission
        spy.clear();
        model.proxyObject(1)->setProperty("extraValue", 2);
        sourceModel.remove(1);
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 0);
    }

    void removingExposedRoleTest() {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);
        delegate.setData(R"(
            import QtQml 2.15
            QtObject {
                property string name: "delegate"
                property int extraValue: 42
            }
        )", QUrl());

        ListModelWrapper sourceModel(engine, R"([ { "name": "source" } ])");

        ObjectProxyModel model;
        model.setSourceModel(sourceModel);
        model.setDelegate(&delegate);
        model.setExposedRoles({ QStringLiteral("name"),
                                QStringLiteral("extraValue") });

        const auto nameRole = roleForName(model.roleNames(), "name");
        QCOMPARE(model.index(0, 0).data(nameRole), QStringLiteral("delegate"));

        model.setExposedRoles({ QStringLiteral("extraValue") });

        const auto extraValueRole = roleForName(model.roleNames(), "extraValue");
        QCOMPARE(model.index(0, 0).data(nameRole), QStringLiteral("source"));
        QCOMPARE(model.index(0, 0).data(extraValueRole), 42);

        // removed role is not notified any more
        QSignalSpy spy(&model, &ObjectProxyModel::dataChanged);
        model.proxyObject(0)->setProperty("extraValue", 43);
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(2).value<QVector<int>>(),
                 QVector<int>{ extraValueRole });

        model.setExposedRoles({});
        QCOMPARE(model.index(0, 0).data(nameRole), QStringLiteral("source"));
        QVERIFY(!model.index(0, 0).data(extraValueRole).isValid());
    }

    // Handlers in delegate's instances are called synchronously when the source
    // data are updated and may change the configuration of the model.
    void reconfiguringOnSourceModelDataChangeTest_data() {
        QTest::addColumn<QString>("change");

        QTest::newRow("delegate") << "delegate";
        QTest::newRow("expectedRoles") << "expectedRoles";
        QTest::newRow("exposedRoles") << "exposedRoles";
    }

    void reconfiguringOnSourceModelDataChangeTest() {
        QFETCH(QString, change);

        QQmlEngine engine;
        const QByteArray source = R"(
            import QtQml 2.15
            QtObject {
                property var first: model.first
                property var second: model.second

                onFirstChanged: change()
                onSecondChanged: change()

                function change() {
                    const property = proxy.objectName
                    proxy.objectName = ""

                    if (property === "delegate")
                        proxy.delegate = replacement
                    else if (property !== "")
                        proxy[property] = ["first"]
                }
            }
        )";

        QQmlComponent delegate(&engine);
        QQmlComponent replacement(&engine);

        TestModel sourceModel({
            { "first", { "a1", "a2", "a3" }},
            { "second", { "b1", "b2", "b3" }}
        });

        ObjectProxyModel model;
        engine.rootContext()->setContextProperty("proxy", &model);
        engine.rootContext()->setContextProperty("replacement", &replacement);
        delegate.setData(source, QUrl());
        replacement.setData(source, QUrl());

        model.setSourceModel(&sourceModel);
        model.setDelegate(&delegate);
        model.setExpectedRoles({ "first", "second" });
        model.setExposedRoles({ "first", "second" });

        QPointer<QObject> oldObject = model.proxyObject(0);
        QVERIFY(oldObject);
        QVERIFY(model.proxyObject(1));
        QVERIFY(model.proxyObject(2));

        // all rows and roles changed at once
        {
            QSignalBlocker blocker(&sourceModel);

            for (int row = 0; row < 3; row++) {
                sourceModel.update(row, 0, QString("c%1").arg(row + 1));
                sourceModel.update(row, 1, QString("d%1").arg(row + 1));
            }
        }

        model.setObjectName(change); // the next handler changes that property
        emit sourceModel.dataChanged(sourceModel.index(0, 0),
                                     sourceModel.index(2, 0));

        QCOMPARE(model.objectName(), QString());
        QTRY_VERIFY(oldObject.isNull());

        for (int row = 0; row < 3; row++) {
            auto object = model.proxyObject(row);

            QVERIFY(object);
            QCOMPARE(object->property("first"), QString("c%1").arg(row + 1));

            if (change != "expectedRoles")
                QCOMPARE(object->property("second"), QString("d%1").arg(row + 1));
        }
    }

    // Component.onCompleted is called while the object of a row is being created,
    // changing the configuration of the model at that point is not supported.
    void reconfiguringOnRowObjectCreationTest_data() {
        QTest::addColumn<QString>("change");

        QTest::newRow("delegate") << "delegate";
        QTest::newRow("expectedRoles") << "expectedRoles";
        QTest::newRow("exposedRoles") << "exposedRoles";
    }

    void reconfiguringOnRowObjectCreationTest() {
        QFETCH(QString, change);

        QQmlEngine engine;
        QQmlComponent delegate(&engine);
        QQmlComponent replacement(&engine);

        TestModel sourceModel({
            { "first", { "a1", "a2" }},
            { "second", { "b1", "b2" }}
        });

        const auto property = change.toUtf8();
        const auto value = change == "delegate"
                ? QVariant::fromValue(&replacement)
                : QVariant(QStringList{ "first" });

        ObjectProxyModel model;
        engine.rootContext()->setContextProperty("proxy", &model);
        engine.rootContext()->setContextProperty("change", change);
        engine.rootContext()->setContextProperty("value", value);

        delegate.setData(R"(
            import QtQml 2.15
            QtObject {
                property string first: "old " + model.first
                property string label: first + model.second

                Component.onCompleted: proxy[change] = value
            }
        )", QUrl());

        replacement.setData(R"(
            import QtQml 2.15
            QtObject {
                property string first: "new " + model.first
            }
        )", QUrl());

        model.setSourceModel(&sourceModel);
        model.setDelegate(&delegate);
        model.setExpectedRoles({ "first", "second" });
        model.setExposedRoles({ "first", "label" });

        const auto previousValue = model.property(property);
        const auto roles = model.roleNames();
        const auto labelRole = roleForName(roles, "label");

        ModelSignalsSpy signalsSpy(&model);

        // reading the role creates the object, the change is ignored
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(
                                 "^ObjectProxyModel: " + change + " cannot be changed"));
        QCOMPARE(model.index(0, 0).data(labelRole), "old a1b1");

        QCOMPARE(model.property(property), previousValue);
        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(signalsSpy.count(), 0);
        QCOMPARE(model.index(0, 0).data(labelRole), "old a1b1");

        // the same change is accepted when no object is being created
        QVERIFY(model.setProperty(property, value));
        QCOMPARE(model.property(property), value);

        const auto firstRole = roleForName(model.roleNames(), "first");
        QCOMPARE(model.index(0, 0).data(firstRole),
                 change == "delegate" ? "new a1" : "old a1");
    }

    void changingDelegateTest() {
        QQmlEngine engine;
        QQmlComponent delegate1(&engine);
        delegate1.setData(R"(
            import QtQml 2.15
            QtObject {
                property string name: model.name + " 1"
            }
        )", QUrl());

        QQmlComponent delegate2(&engine);
        delegate2.setData(R"(
            import QtQml 2.15
            QtObject {
                property string name: model.name + " 2"
            }
        )", QUrl());

        ListModelWrapper sourceModel(engine, R"([
            { "name": "a" }, { "name": "b" }
        ])");

        ObjectProxyModel model;
        model.setSourceModel(sourceModel);
        model.setDelegate(&delegate1);
        model.setExpectedRoles({ QStringLiteral("name") });
        model.setExposedRoles({ QStringLiteral("name") });

        const auto role = roleForName(model.roleNames(), "name");
        QCOMPARE(model.index(0, 0).data(role), QStringLiteral("a 1"));
        QCOMPARE(model.index(1, 0).data(role), QStringLiteral("b 1"));

        QPointer<QObject> oldObject = model.proxyObject(0);
        bool oldObjectAvailable = false;
        QVariant notifiedValue;

        QSignalSpy spy(&model, &ObjectProxyModel::dataChanged);
        connect(&model, &ObjectProxyModel::dataChanged, this, [&] {
            oldObjectAvailable = !oldObject.isNull();
            notifiedValue = model.index(0, 0).data(role);
        });

        model.setDelegate(&delegate2);

        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0), model.index(0, 0));
        QCOMPARE(spy.at(0).at(1), model.index(1, 0));
        QCOMPARE(notifiedValue, QStringLiteral("a 2"));
        QCOMPARE(model.index(1, 0).data(role), QStringLiteral("b 2"));

        // old objects are released after users of the model are notified
        QVERIFY(oldObjectAvailable);
        QTRY_VERIFY(oldObject.isNull());

        // new objects follow the source
        sourceModel.setProperty(1, QStringLiteral("name"), QStringLiteral("c"));
        QCoreApplication::processEvents();
        QCOMPARE(model.index(1, 0).data(role), QStringLiteral("c 2"));

        // new objects notify about changes, changed directly because changes of
        // the source are notified anyway
        spy.clear();
        model.proxyObject(1)->setProperty("name", "d");
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0), model.index(1, 0));
        QCOMPARE(spy.at(0).at(1), model.index(1, 0));
        QCOMPARE(model.index(1, 0).data(role), QStringLiteral("d"));

        model.setDelegate(nullptr);
        QCOMPARE(model.proxyObject(0), nullptr);
        QCOMPARE(model.index(0, 0).data(role), QStringLiteral("a"));
    }

    void addingRolesToExistingRowsTest() {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);
        delegate.setData(R"(
            import QtQml 2.15
            QtObject {
                property var label: model.name
                property int extraValue: 1
            }
        )", QUrl());

        ListModelWrapper sourceModel(engine, R"([ { "name": "a" } ])");

        ObjectProxyModel model;
        model.setSourceModel(sourceModel);
        model.setDelegate(&delegate);
        model.setExposedRoles({ QStringLiteral("label") });

        // users of the model may refer to old objects until the reset is done
        QPointer<QObject> oldObject = model.proxyObject(0);
        bool oldObjectAvailable = false;
        QVERIFY(oldObject);

        connect(&model, &ObjectProxyModel::modelReset, this, [&] {
            oldObjectAvailable = !oldObject.isNull();
        });

        // added expected role is available in the delegate
        model.setExpectedRoles({ QStringLiteral("name") });
        QVERIFY(oldObjectAvailable);
        QTRY_VERIFY(oldObject.isNull());

        const auto labelRole = roleForName(model.roleNames(), "label");
        QCOMPARE(model.index(0, 0).data(labelRole), QStringLiteral("a"));

        // change of added exposed role is notified
        oldObject = model.proxyObject(0);
        oldObjectAvailable = false;

        model.setExposedRoles({ QStringLiteral("label"),
                                QStringLiteral("extraValue") });
        QVERIFY(oldObjectAvailable);
        QTRY_VERIFY(oldObject.isNull());

        QVERIFY(model.proxyObject(0));
        QCoreApplication::processEvents();

        QSignalSpy spy(&model, &ObjectProxyModel::dataChanged);
        model.proxyObject(0)->setProperty("extraValue", 2);
        QCoreApplication::processEvents();
        QCOMPARE(spy.count(), 1);

        const auto extraValueRole = roleForName(model.roleNames(), "extraValue");
        QCOMPARE(model.index(0, 0).data(extraValueRole), 2);
    }

    void exposedPropertiesLayoutTest() {
        qmlRegisterType<VaryingObject>("ObjectProxyModelTest", 1, 0, "VaryingObject");

        QQmlEngine engine;

        // the same properties at different positions
        QQmlComponent delegate1(&engine);
        delegate1.setData(R"(
            import QtQml 2.15
            QtObject {
                property int extraValue: 100
                property int otherValue: 200
            }
        )", QUrl());

        QQmlComponent delegate2(&engine);
        delegate2.setData(R"(
            import QtQml 2.15
            QtObject {
                property int otherValue: 200
                property int padding: -1
                property int extraValue: 100
            }
        )", QUrl());

        // position different in every instance
        QQmlComponent delegate3(&engine);
        delegate3.setData(R"(
            import ObjectProxyModelTest 1.0
            VaryingObject {}
        )", QUrl());

        ListModelWrapper sourceModel(engine, R"([
            { "name": "0" }, { "name": "1" }, { "name": "2" }, { "name": "3" }
        ])");

        ObjectProxyModel model;
        model.setSourceModel(sourceModel);
        model.setExposedRoles({ QStringLiteral("extraValue"),
                                QStringLiteral("otherValue"),
                                QStringLiteral("undefined") });

        const auto extraRole = roleForName(model.roleNames(), "extraValue");
        const auto otherRole = roleForName(model.roleNames(), "otherValue");
        const auto undefinedRole = roleForName(model.roleNames(), "undefined");

        for (auto delegate : { &delegate1, &delegate2, &delegate3, &delegate1 }) {
            model.setDelegate(delegate);

            for (int i = 0; i < model.rowCount(); i++) {
                const auto index = model.index(i, 0);

                QVERIFY(model.proxyObject(i));
                QCOMPARE(index.data(extraRole), 100);
                QCOMPARE(index.data(otherRole), 200);
                QVERIFY(!index.data(undefinedRole).isValid());
            }

            QCoreApplication::processEvents();

            for (int i = 0; i < model.rowCount(); i++) {
                QSignalSpy spy(&model, &ObjectProxyModel::dataChanged);

                model.proxyObject(i)->setProperty("otherValue", 300 + i);
                QCoreApplication::processEvents();

                QCOMPARE(spy.count(), 1);
                QCOMPARE(spy.at(0).at(0), model.index(i, 0));
                QCOMPARE(spy.at(0).at(1), model.index(i, 0));
                QCOMPARE(model.index(i, 0).data(otherRole), 300 + i);
                QCOMPARE(model.index(i, 0).data(extraRole), 100);
            }

            // properties added dynamically are not a part of the meta-object
            model.proxyObject(1)->setProperty("undefined", 5);
            QCOMPARE(model.index(1, 0).data(undefinedRole), 5);
        }
    }

    // Property of a base type is still present in the object when a derived type
    // declares another one of the same name.
    void hiddenPropertyAfterChangingDelegateTest() {
        QQmlEngine engine;

        QQmlComponent delegate1(&engine);
        delegate1.setData(R"(
            import QtQml 2.15
            QtObject {
                objectName: "base"
            }
        )", QUrl());

        QQmlComponent delegate2(&engine);
        delegate2.setData(R"(
            import QtQml 2.15
            QtObject {
                property string objectName: "derived"
            }
        )", QUrl());

        ListModelWrapper sourceModel(engine, R"([ { "name": "a" } ])");

        ObjectProxyModel model;
        model.setSourceModel(sourceModel);
        model.setExposedRoles({ QStringLiteral("objectName") });

        const auto role = roleForName(model.roleNames(), "objectName");

        model.setDelegate(&delegate1);
        QCOMPARE(model.index(0, 0).data(role), QStringLiteral("base"));

        model.setDelegate(&delegate2);
        QCOMPARE(model.index(0, 0).data(role), QStringLiteral("derived"));

        QCoreApplication::processEvents();

        QSignalSpy spy(&model, &ObjectProxyModel::dataChanged);
        model.proxyObject(0)->setProperty("objectName", "changed");
        QCoreApplication::processEvents();

        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.index(0, 0).data(role), QStringLiteral("changed"));
    }

    void failedDelegateCreationTest() {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);

        // error, component is not ready
        delegate.setData(QByteArrayLiteral(R"(
            import QtQml 2.15

            QtObject {
                undefinedProperty: 1
            }
        )"), QUrl());

        TestModel sourceModel({
           { "value", { QVariant::fromValue(InstanceCounter{}) }}
        });

        const auto instances = InstanceCounter::instances;

        ObjectProxyModel model;
        model.setSourceModel(&sourceModel);
        model.setExpectedRoles({ QStringLiteral("value") });
        model.setDelegate(&delegate);

        const QRegularExpression anyMessage(QStringLiteral(".*"));

        for (int i = 0; i < 10; i++) {
            QTest::ignoreMessage(QtWarningMsg, anyMessage);
            QCOMPARE(model.proxyObject(0), nullptr);
        }

        // Values held by objects exposed as "model" are released by the garbage
        // collector, which may need multiple runs and the event loop (Qt 6.8).
        const auto liveInstances = [&engine] {
            engine.collectGarbage();
            return InstanceCounter::instances;
        };

        QTRY_COMPARE(liveInstances(), instances);
    }

    void sourceChangedByDelegateTest_data()
    {
        QTest::addColumn<QString>("change");
        QTest::addColumn<QStringList>("labels");

        QTest::newRow("insert") << "insert(0, { name: 'new' })"
                                << QStringList { "new 0", "a 1", "b 2" };
        QTest::newRow("move") << "move(0, 1, 1)" << QStringList { "b 0", "a 1" };
        QTest::newRow("remove") << "remove(0)" << QStringList { "b 0" };
        QTest::newRow("clear") << "clear()" << QStringList {};
    }

    // The delegate changes the source model while being created
    void sourceChangedByDelegateTest()
    {
        QFETCH(QString, change);
        QFETCH(QStringList, labels);

        QQmlEngine engine;
        QQmlComponent delegate(&engine);
        delegate.setData(QStringLiteral(R"(
            import QtQml
            QtObject {
                readonly property string label: model.name + " " + model.index
                Component.onCompleted: {
                    if (!state.done) {
                        state.done = true
                        source.%1
                    }
                }
            }
        )").arg(change).toUtf8(), QUrl());

        ListModelWrapper sourceModel(engine, R"([{ name: "a" }, { name: "b" }])");

        engine.globalObject().setProperty("state", engine.evaluate("({ done: false })"));
        engine.rootContext()->setContextProperty("source", sourceModel.model());

        ObjectProxyModel model;
        model.setSourceModel(sourceModel);
        model.setExpectedRoles({ QStringLiteral("name") });
        model.setExposedRoles({ QStringLiteral("label") });
        model.setDelegate(&delegate);

        const auto label = [&model](int row) {
            return model.index(row, 0).data(model.roleNames().key("label")).toString();
        };

        label(0);

        QStringList result;
        for (int i = 0; i < model.rowCount(); i++)
            result << label(i);

        QCOMPARE(result, labels);
    }

    void sourceModelDestroyed()
    {
        auto source = std::make_unique<TestModel>(QList<QPair<QString, QVariantList>> {
            { "key", { "a", "b", "c" }}, { "name", { "n1", "n2", "n3" }}
        });

        ObjectProxyModel model;
        model.setSourceModel(source.get());
        QCOMPARE(model.rowCount(), 3);

        QSignalSpy aboutToBeResetSpy(&model, &QAbstractItemModel::modelAboutToBeReset);
        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);

        source.reset();

        // other users of the source model may be not notified yet
        QCOMPARE(aboutToBeResetSpy.count(), 0);

        QCoreApplication::processEvents();

        QCOMPARE(aboutToBeResetSpy.count(), 1);
        QCOMPARE(resetSpy.count(), 1);
        QCOMPARE(model.sourceModel(), nullptr);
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

        ObjectProxyModel model;
        model.setSourceModel(source.get());

        source.reset();
        model.setSourceModel(&source2);

        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
        QCoreApplication::processEvents();

        QCOMPARE(resetSpy.count(), 0);
        QCOMPARE(model.sourceModel(), &source2);
        QCOMPARE(model.rowCount(), 2);
    }

    void nestedRowsTest()
    {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);

        delegate.setData(R"(
            import QtQml

            QtObject {
                property string label: "[" + model.name + "]"
                property int row: model.index
            }
        )", QUrl());

        TreeModel source({ "A", "B", "C" });

        ObjectProxyModel model;
        model.setSourceModel(&source);
        model.setExpectedRoles({ "name" });
        model.setExposedRoles({ "label", "row" });
        model.setDelegate(&delegate);

        const auto labelRole = roleForName(model.roleNames(), "label");
        const auto rowRole = roleForName(model.roleNames(), "row");
        const auto labels = [&] {
            QStringList labels;
            for (int i = 0; i < model.rowCount(); i++)
                labels << model.index(i, 0).data(labelRole).toString()
                          + model.index(i, 0).data(rowRole).toString();
            return labels.join("");
        };

        QCOMPARE(labels(), "[A]0[B]1[C]2");

        // changes within the nested level
        const auto parent = [&source] { return source.index(0, 0); };

        for (int i = 0; i < 6; i++)
            source.insert(QString::number(i), i, parent());

        source.rename("x", source.index(1, 0, parent()));
        source.rename("y", source.index(5, 0, parent()));
        QVERIFY(source.move(0, parent(), 3, parent()));
        source.remove(1, parent());

        QCOMPARE(labels(), "[A]0[B]1[C]2");

        // from the nested level to the top one, other row objects are kept
        const auto proxyA = model.proxyObject(0);
        const auto proxyB = model.proxyObject(1);

        QVERIFY(source.move(0, parent(), 1, {}));
        QCOMPARE(labels(), "[A]0[x]1[B]2[C]3");
        QCOMPARE(model.proxyObject(0), proxyA);
        QCOMPARE(model.proxyObject(2), proxyB);

        // from the top level to the nested one
        QVERIFY(source.move(2, {}, 0, parent()));
        QCOMPARE(labels(), "[A]0[x]1[C]2");
        QCOMPARE(model.proxyObject(0), proxyA);

        source.rename("D", source.index(2, 0));
        QCOMPARE(labels(), "[A]0[x]1[D]2");
    }

    void matchUsesExposedRoles()
    {
        QQmlEngine engine;
        QQmlComponent delegate(&engine);
        delegate.setData(QByteArrayLiteral(R"(
            import QtQml
            QtObject {
                readonly property string name: "new " + model.name
                readonly property string extra: "extra " + model.name
            }
        )"), QUrl());

        ListModelWrapper sourceModel(engine, R"([{ name: "a" }, { name: "b" }])");

        ObjectProxyModel model;
        model.setSourceModel(sourceModel);
        model.setExpectedRoles({ QStringLiteral("name") });
        model.setExposedRoles({ QStringLiteral("name"), QStringLiteral("extra") });
        model.setDelegate(&delegate);

        const auto find = [&model](const QByteArray& role, const QString& value) {
            const auto indexes = model.match(model.index(0, 0),
                                             model.roleNames().key(role), value,
                                             1, Qt::MatchExactly);
            return indexes.isEmpty() ? -1 : indexes.first().row();
        };

        QCOMPARE(find("name", "new b"), 1);
        QCOMPARE(find("name", "b"), -1);
        QCOMPARE(find("extra", "extra b"), 1);
    }
};

QTEST_MAIN(TestObjectProxyModel)
#include "tst_ObjectProxyModel.moc"
