#include <qtmodelstoolkit/modelentry.h>
#include <qtmodelstoolkit/snapshotmodel.h>

#include <qtmodelstoolkit/testing/listmodelwrapper.h>
#include <qtmodelstoolkit/testing/modelsignalsspy.h>
#include <qtmodelstoolkit/testing/testmodel.h>
#include <qtmodelstoolkit/testing/treemodel.h>

#include <QJsonArray>
#include <QJsonObject>
#include <QMetaObject>
#include <QObject>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QTest>
#include <QRegularExpression>
#include <memory>

using namespace qtmt;

class TestModelEntry : public QObject
{
    Q_OBJECT
    ModelEntry* testObject;
    QMetaProperty sourceModelProperty;
    QMetaProperty keyProperty;
    QMetaProperty valueProperty;
    QMetaProperty rolesProperty;
    QMetaProperty modelItemProperty;
    QMetaProperty availableProperty;
    QMetaProperty rowProperty;
    QMetaProperty cacheOnRemovalProperty;
    QMetaProperty itemRemovedFromCacheProperty;

    using Ranges = QList<QPair<int, int>>;

private slots:
    void init()
    {
        testObject = new ModelEntry();

        auto getProperty = [obj = this->testObject](const char *name) {
            return obj->metaObject()->property(obj->metaObject()->indexOfProperty(name));
        };

        sourceModelProperty = getProperty("sourceModel");
        keyProperty = getProperty("key");
        valueProperty = getProperty("value");
        modelItemProperty = getProperty("item");
        rolesProperty = getProperty("roles");
        availableProperty = getProperty("available");
        rowProperty = getProperty("row");
        cacheOnRemovalProperty = getProperty("cacheOnRemoval");
        itemRemovedFromCacheProperty = getProperty("itemRemovedFromModel");
    }

    void cleanup()
    {
        delete testObject;
        testObject = nullptr;
    }

    void initializationTest()
    {
        // testing default values and properties
        QCOMPARE(testObject->sourceModel(), nullptr);
        QCOMPARE(sourceModelProperty.isValid(), true);
        QCOMPARE(sourceModelProperty.isRequired(), true);
        QCOMPARE(sourceModelProperty.isWritable(), true);
        QCOMPARE(sourceModelProperty.hasNotifySignal(), true);
        QCOMPARE(sourceModelProperty.read(testObject), QVariant::fromValue<QAbstractItemModel*>(nullptr));

        QCOMPARE(testObject->roles(), {});
        QCOMPARE(rolesProperty.isValid(), true);
        QCOMPARE(rolesProperty.isWritable(), false);
        QCOMPARE(rolesProperty.hasNotifySignal(), true);
        QCOMPARE(rolesProperty.read(testObject), testObject->roles());

        QVERIFY(testObject->item() != nullptr);
        QCOMPARE(modelItemProperty.isValid(), true);
        QCOMPARE(modelItemProperty.isWritable(), false);
        QCOMPARE(modelItemProperty.hasNotifySignal(), true);
        QCOMPARE(modelItemProperty.read(testObject), QVariant::fromValue<QQmlPropertyMap*>(testObject->item()));

        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.isValid(), true);
        QCOMPARE(availableProperty.isWritable(), false);
        QCOMPARE(availableProperty.hasNotifySignal(), true);
        QCOMPARE(availableProperty.read(testObject), false);

        QCOMPARE(testObject->row(), -1);
        QCOMPARE(rowProperty.isValid(), true);
        QCOMPARE(rowProperty.isWritable(), false);
        QCOMPARE(rowProperty.hasNotifySignal(), true);
        QCOMPARE(rowProperty.read(testObject), -1);

        // testing property setters
        QQmlEngine engine;
        ListModelWrapper sourceModel(
            engine, QJsonArray{QJsonObject{{"key", 1}, {"color", "red"}}, QJsonObject{{"key", 2}, {"color", "blue"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // testing source model property
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(sourceModel.model())),
                 true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);
        QCOMPARE(testObject->sourceModel(), static_cast<QAbstractItemModel*>(sourceModel.model()));
        QCOMPARE(sourceModelProperty.read(testObject), QVariant::fromValue<QAbstractItemModel*>(sourceModel.model()));

        // testing filter property
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);
        QCOMPARE(testObject->key(), "key");
        QCOMPARE(keyProperty.read(testObject), "key");
        QCOMPARE(testObject->value(), 1);
        QCOMPARE(valueProperty.read(testObject), 1);

        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);

        QStringList expectedRoles{"key", "color"};
        auto roles = testObject->roles();
        auto rolesVariant = rolesProperty.read(testObject);

        QCOMPARE(roles, rolesVariant);
        QVERIFY(roles.size() == 2);
        QCOMPARE(roles.contains("key"), true);
        QCOMPARE(roles.contains("color"), true);

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");
        QCOMPARE(modelItemProperty.read(testObject), QVariant::fromValue<QQmlPropertyMap*>(testObject->item()));
    }

    void reversePropertyInitializationTest()
    {
        // setting the filter and then the source model
        QQmlEngine engine;
        ListModelWrapper sourceModel(
            engine, QJsonArray{QJsonObject{{"key", 1}, {"color", "red"}}, QJsonObject{{"key", 2}, {"color", "blue"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // write the filter first
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 0);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        QCOMPARE(testObject->key(), "key");
        QCOMPARE(keyProperty.read(testObject), "key");
        QCOMPARE(testObject->value(), 1);
        QCOMPARE(valueProperty.read(testObject), 1);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.read(testObject), false);
        QCOMPARE(testObject->roles(), {});
        QCOMPARE(rolesProperty.read(testObject), testObject->roles());
        QCOMPARE(testObject->row(), -1);
        QCOMPARE(rowProperty.read(testObject), -1);

        // write the source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(sourceModel.model())),
                 true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->sourceModel(), static_cast<QAbstractItemModel*>(sourceModel.model()));
        QCOMPARE(sourceModelProperty.read(testObject), QVariant::fromValue<QAbstractItemModel*>(sourceModel.model()));
        QCOMPARE(testObject->key(), "key");
        QCOMPARE(keyProperty.read(testObject), "key");
        QCOMPARE(testObject->value(), 1);
        QCOMPARE(valueProperty.read(testObject), 1);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);

        // testing the output properties
        auto roles = testObject->roles();
        auto rolesVariant = rolesProperty.read(testObject);

        QCOMPARE(roles, rolesVariant);
        QVERIFY(roles.size() == 2);
        QCOMPARE(roles.contains("key"), true);
        QCOMPARE(roles.contains("color"), true);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");
        QCOMPARE(modelItemProperty.read(testObject), QVariant::fromValue<QQmlPropertyMap*>(testObject->item()));

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
    }

    // testing source model change
    // test cases:
    // 1. source model is changed to a new model with the same roles. The item should be updated with the new model's data.
    // 2. source model is changed to a new model with the same roles, but not containing the data. The item should be invalidated.
    // 3. source model is changed to a new model with different roles. The item should be invalidated.
    // 4. source model is changed to a new model with different roles, but contains the right key and value. The item
    // should be updated with the new model's data.
    // 5. source model is changed to empty model. The item should be cleared.
    // 6. source model is changed to the same model. The item should not be updated.
    void sourceChangedAfterMatchTest_data()
    {
        QJsonArray initialSource{QJsonObject{{"key", 1}, {"color", "red"}}, QJsonObject{{"key", 2}, {"color", "blue"}}};

        QJsonArray similarSourceWithMatch{QJsonObject{{"key", 1}, {"color", "green"}},
                                          QJsonObject{{"key", 3}, {"color", "yellow"}}};

        QJsonArray similarSourceNoMatch{QJsonObject{{"key", 3}, {"color", "green"}},
                                        QJsonObject{{"key", 4}, {"color", "yellow"}}};

        QJsonArray differentRolesSource{QJsonObject{{"other_key", 1}, {"other_color", "red"}},
                                        QJsonObject{{"other_key", 2}, {"other_color", "blue"}}};

        QJsonArray sameKeyDifferentRolesWithMatch{
            QJsonObject{{"key", 1}, {"other_color", "red"}},
            QJsonObject{{"key", 2}, {"other_color", "blue"}},
            QJsonObject{{"key", 3}, {"other_color", "green"}},
        };

        QTest::addColumn<QJsonArray>("initialSource");
        QTest::addColumn<QJsonArray>("secondSource");
        QTest::addColumn<int>("matchingKey");
        QTest::addColumn<int>("matchingRowInSecondSource");
        QTest::addColumn<bool>("expectedAvailable");
        QTest::addColumn<bool>("expectedItemChange");

        QTest::newRow("1. source model is changed to a new model with the same roles. The item should be updated with "
                      "the new model's data.")
            << initialSource << similarSourceWithMatch << 1 << 0 << true << false;

        QTest::newRow("2. source model is changed to a new model with the same roles, but not containing the data. The "
                      "item should be invalidated.")
            << initialSource << similarSourceNoMatch << -1 << -1 << false << true;

        QTest::newRow("3. source model is changed to a new model with different roles. The item should be invalidated.")
            << initialSource << differentRolesSource << -1 << -1 << false << true;

        QTest::newRow("4. source model is changed to a new model with different roles, but contains the right key and "
                      "value. The item should be updated with the new model's data.")
            << initialSource << sameKeyDifferentRolesWithMatch << 1 << 0 << true << true;

        QTest::newRow("5. source model is changed to empty model. The item should be cleared.")
            << initialSource << QJsonArray{} << -1 << -1 << false << true;

        QTest::newRow("6. source model is changed to the same model. The item should not be updated.")
            << initialSource << initialSource << 1 << 0 << true << false;
    }

    void sourceChangedAfterMatchTest()
    {
        QFETCH(QJsonArray, initialSource);
        QFETCH(QJsonArray, secondSource);
        QFETCH(int, matchingKey);
        QFETCH(int, matchingRowInSecondSource);

        QFETCH(bool, expectedAvailable);
        QFETCH(bool, expectedItemChange);

        QQmlEngine engine;
        ListModelWrapper initialSourceModel(engine, initialSource);
        ListModelWrapper secondSourceModel(engine, secondSource);

        auto initialRoles = initialSourceModel.model()->roleNames().values();
        auto secondSourceRoles = secondSourceModel.model()->roleNames().values();

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(
            sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(initialSourceModel.model())),
            true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        QCOMPARE(testObject->roles(), {});
        QCOMPARE(rolesProperty.read(testObject), testObject->roles());

        // setting the filter -> initial setup matches the first row
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);

        for(const auto& role : initialRoles)
            QCOMPARE(testObject->roles().contains(role), true);

        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);

        QCOMPARE(testObject->item()->value(initialRoles[0]),
                 initialSource.at(0).toObject().value(initialRoles[0]).toVariant());
        QCOMPARE(testObject->item()->value(initialRoles[1]),
                 initialSource.at(0).toObject().value(initialRoles[1]).toVariant());

        QCOMPARE(valueProperty.write(testObject, matchingKey), true);

        QCOMPARE(
            sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(secondSourceModel.model())),
            true);

        QCOMPARE(sourceModelChangedSpy.count(), 2);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), matchingKey == 1 ? 1 : 2);
        QCOMPARE(itemChangedSpy.count(), expectedItemChange ? 2 : 1);
        QCOMPARE(availableChangedSpy.count(), expectedAvailable ? 1 : 2);

        if(expectedAvailable)
        {
            for(const auto& role : secondSourceRoles)
                QCOMPARE(testObject->roles().contains(role), true);

            QCOMPARE(testObject->item()->value(secondSourceRoles[0]),
                     secondSource.at(0).toObject().value(secondSourceRoles[0]).toVariant());
            QCOMPARE(testObject->item()->value(secondSourceRoles[1]),
                     secondSource.at(0).toObject().value(secondSourceRoles[1]).toVariant());
        }

        QCOMPARE(testObject->available(), expectedAvailable);
        QCOMPARE(availableProperty.read(testObject), expectedAvailable);

        QCOMPARE(testObject->row(), matchingRowInSecondSource);
        QCOMPARE(rowProperty.read(testObject), matchingRowInSecondSource);
    }

    void filterChangedTest()
    {
        QQmlEngine engine;
        ListModelWrapper sourceModel(
            engine, QJsonArray{QJsonObject{{"key", 1}, {"color", "red"}}, QJsonObject{{"key", 2}, {"color", "blue"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(sourceModel.model())),
                 true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->key(), "key");
        QCOMPARE(keyProperty.read(testObject), "key");
        QCOMPARE(testObject->value(), 1);
        QCOMPARE(valueProperty.read(testObject), 1);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(rolesProperty.read(testObject), testObject->roles());
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);

        // changing the filter
        QCOMPARE(keyProperty.write(testObject, "color"), true);
        QCOMPARE(valueProperty.write(testObject, "blue"), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 2);
        QCOMPARE(valueChangedSpy.count(), 2);
        QCOMPARE(itemChangedSpy.count(), 3);
        QCOMPARE(availableChangedSpy.count(), 3);
        QCOMPARE(rolesChangedSpy.count(), 3);
        QCOMPARE(rowChangedSpy.count(), 3);

        QCOMPARE(testObject->key(), "color");
        QCOMPARE(keyProperty.read(testObject), "color");
        QCOMPARE(testObject->value(), "blue");
        QCOMPARE(valueProperty.read(testObject), "blue");
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(rolesProperty.read(testObject), testObject->roles());
        QCOMPARE(testObject->row(), 1);
        QCOMPARE(rowProperty.read(testObject), 1);

        // Changing the filter to non-matching filter -> the item should be invalidated
        QCOMPARE(keyProperty.write(testObject, "other_key"), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 3);
        QCOMPARE(valueChangedSpy.count(), 2);
        QCOMPARE(itemChangedSpy.count(), 4);
        QCOMPARE(availableChangedSpy.count(), 4);
        QCOMPARE(rolesChangedSpy.count(), 4);
        QCOMPARE(rowChangedSpy.count(), 4);

        QCOMPARE(testObject->key(), "other_key");
        QCOMPARE(keyProperty.read(testObject), "other_key");
        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.read(testObject), false);
        QCOMPARE(testObject->roles(), {});
        QCOMPARE(rolesProperty.read(testObject), testObject->roles());
        QCOMPARE(testObject->row(), -1);
        QCOMPARE(rowProperty.read(testObject), -1);
    }

    void rolesChangedTest()
    {
        QQmlEngine engine;
        ListModelWrapper sourceModel(
            engine, QJsonArray{QJsonObject{{"key", 1}, {"color", "red"}}, QJsonObject{{"key", 2}, {"color", "blue"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(sourceModel.model())),
                 true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->key(), "key");
        QCOMPARE(keyProperty.read(testObject), "key");
        QCOMPARE(testObject->value(), 1);
        QCOMPARE(valueProperty.read(testObject), 1);

        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(rolesProperty.read(testObject), testObject->roles());
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");
        QCOMPARE(testObject->roles().size(), 2);

        // changing the other roles, except for the key
        ListModelWrapper secondsourceModel(
            engine,
            QJsonArray{QJsonObject{{"key", 1}, {"other_color", "red"}, {"other_role", 1}},
                       QJsonObject{{"key", 2}, {"other_color", "blue"}, {"other_role", 2}}});
        QCOMPARE(
            sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(secondsourceModel.model())),
            true);

        QCOMPARE(sourceModelChangedSpy.count(), 2);
        QCOMPARE(itemChangedSpy.count(), 2);
        QCOMPARE(rolesChangedSpy.count(), 2);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->roles().size(), 3);
        QCOMPARE(testObject->roles().contains("key"), true);
        QCOMPARE(testObject->roles().contains("other_color"), true);
        QCOMPARE(testObject->roles().contains("other_role"), true);
        QCOMPARE(rolesProperty.read(testObject), testObject->roles());

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("other_color"), "red");
        QCOMPARE(testObject->item()->value("other_role"), 1);

        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);

        // changing the roles including the key
        ListModelWrapper thirdsourceModel(
            engine,
            QJsonArray{QJsonObject{{"other_key", 1}, {"other_color", "red"}, {"other_role", 1}},
                       QJsonObject{{"other_key", 2}, {"other_color", "blue"}, {"other_role", 2}}});

        QCOMPARE(
            sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(thirdsourceModel.model())),
            true);

        QCOMPARE(sourceModelChangedSpy.count(), 3);
        QCOMPARE(itemChangedSpy.count(), 3);
        QCOMPARE(rolesChangedSpy.count(), 3);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 2);
        QCOMPARE(rowChangedSpy.count(), 2);

        QCOMPARE(testObject->roles().size(), 0);
        QCOMPARE(testObject->row(), -1);

        //try to access previous roles
        QCOMPARE(testObject->item()->value("key"), {});
        QCOMPARE(testObject->item()->value("other_color"), {});
        QCOMPARE(testObject->item()->value("other_role"), {});

        //Update the filter to have a match
        QCOMPARE(keyProperty.write(testObject, "other_key"), true);

        QCOMPARE(itemChangedSpy.count(), 4);
        QCOMPARE(rolesChangedSpy.count(), 4);
        QCOMPARE(sourceModelChangedSpy.count(), 3);
        QCOMPARE(rowChangedSpy.count(), 3);
        QCOMPARE(availableChangedSpy.count(), 3);
        QCOMPARE(keyChangedSpy.count(), 2);
        QCOMPARE(valueChangedSpy.count(), 1);

        QCOMPARE(testObject->roles().size(), 3);
        QCOMPARE(testObject->roles().contains("other_key"), true);
        QCOMPARE(testObject->roles().contains("other_color"), true);
        QCOMPARE(testObject->roles().contains("other_role"), true);

        QCOMPARE(testObject->item()->value("other_key"), 1);
        QCOMPARE(testObject->item()->value("other_color"), "red");
        QCOMPARE(testObject->item()->value("other_role"), 1);

        QCOMPARE(testObject->item(), modelItemProperty.read(testObject).value<QQmlPropertyMap*>());

        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);

        // update filter and the item is not found
        QCOMPARE(valueProperty.write(testObject, 5), true);

        QCOMPARE(itemChangedSpy.count(), 5);
        QCOMPARE(rolesChangedSpy.count(), 5);
        QCOMPARE(sourceModelChangedSpy.count(), 3);
        QCOMPARE(rowChangedSpy.count(), 4);
        QCOMPARE(availableChangedSpy.count(), 4);
        QCOMPARE(keyChangedSpy.count(), 2);
        QCOMPARE(valueChangedSpy.count(), 2);

        QCOMPARE(testObject->roles().size(), 0);
        QCOMPARE(testObject->row(), -1);

        //try to access previous roles
        QCOMPARE(testObject->item()->value("other_key"), {});
        QCOMPARE(testObject->item()->value("other_color"), {});
        QCOMPARE(testObject->item()->value("other_role"), {});

        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.read(testObject), false);
    }

    void rowChangedTest()
    {
        QQmlEngine engine;
        ListModelWrapper sourceModel(
            engine, QJsonArray{QJsonObject{{"key", 1}, {"color", "red"}}, QJsonObject{{"key", 2}, {"color", "blue"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(sourceModel.model())),
                 true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        // changing the row -> key = 1 to key = 3 => item is not found
        sourceModel.set(0, QJsonObject{{"key", 3}, {"color", "green"}});

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 2);
        QCOMPARE(availableChangedSpy.count(), 2);
        QCOMPARE(rolesChangedSpy.count(), 2);
        QCOMPARE(rowChangedSpy.count(), 2);

        QCOMPARE(testObject->row(), -1);
        QCOMPARE(rowProperty.read(testObject), -1);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.read(testObject), false);
        QCOMPARE(testObject->roles().size(), 0);

        QCOMPARE(testObject->item()->value("key"), {});

        // changing the row to key = 1 => item is found
        sourceModel.set(0, QJsonObject{{"key", 1}, {"color", "red"}});
        QCOMPARE(testObject->row(), 0);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 3);
        QCOMPARE(availableChangedSpy.count(), 3);
        QCOMPARE(rolesChangedSpy.count(), 3);
        QCOMPARE(rowChangedSpy.count(), 3);

        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);
        QCOMPARE(testObject->item()->value("key"), 1);
    }

    void rowOfTrackedItemTest()
    {
        QQmlEngine engine;
        ListModelWrapper sourceModel(engine, QJsonArray{
            QJsonObject{{"key", 1}}, QJsonObject{{"key", 2}}, QJsonObject{{"key", 3}}, QJsonObject{{"key", 4}}});

        testObject->setProperty("sourceModel", QVariant::fromValue(sourceModel.model()));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 3);
        QCOMPARE(testObject->row(), 2);

        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);

        // insertion before and after the tracked row
        sourceModel.insert(0, QJsonObject{{"key", 5}});
        QCOMPARE(testObject->row(), 3);
        QCOMPARE(rowChangedSpy.count(), 1);

        sourceModel.append(QJsonArray{QJsonObject{{"key", 6}}});
        QCOMPARE(testObject->row(), 3);
        QCOMPARE(rowChangedSpy.count(), 1);

        // removal before and after the tracked row
        sourceModel.remove(0, 2);
        QCOMPARE(testObject->row(), 1);
        QCOMPARE(rowChangedSpy.count(), 2);

        sourceModel.remove(3);
        QCOMPARE(testObject->row(), 1);
        QCOMPARE(rowChangedSpy.count(), 2);

        // tracked row moved, source: 2, 3, 4
        sourceModel.move(1, 0);
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowChangedSpy.count(), 3);

        // other row moved over the tracked one, keys before: 3, 2, 4
        sourceModel.move(2, 0);
        QCOMPARE(testObject->row(), 1);
        QCOMPARE(rowChangedSpy.count(), 4);

        // move not affecting the tracked row, keys before: 4, 3, 2
        sourceModel.append(QJsonArray{QJsonObject{{"key", 7}}});
        sourceModel.move(2, 3);
        QCOMPARE(testObject->row(), 1);
        QCOMPARE(rowChangedSpy.count(), 4);

        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->item()->value("key"), 3);
        QCOMPARE(itemChangedSpy.count(), 0);
    }

    void sourceModelResetTest()
    {
        QQmlEngine engine;
        ListModelWrapper sourceModel(
            engine, QJsonArray{QJsonObject{{"key", 1}, {"color", "red"}}, QJsonObject{{"key", 2}, {"color", "blue"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(sourceModel.model())),
                 true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");

        // changing the source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(nullptr)), true);

        QCOMPARE(sourceModelChangedSpy.count(), 2);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 2);
        QCOMPARE(availableChangedSpy.count(), 2);
        QCOMPARE(rolesChangedSpy.count(), 2);
        QCOMPARE(rowChangedSpy.count(), 2);

        QCOMPARE(testObject->row(), -1);
        QCOMPARE(rowProperty.read(testObject), -1);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.read(testObject), false);
        QCOMPARE(testObject->roles().size(), 0);

        QCOMPARE(testObject->item()->value("key"), {});
    }

    void itemNotPresentAfterSourceModelResetTest()
    {
        TestModel sourceModel({{"key", {1, 2, 3}}, {"color", {"red", "blue", "green"}}});

        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 3);
        QCOMPARE(testObject->row(), 2);

        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // item still present, in another row
        sourceModel.reset({{"key", {3, 1}}, {"color", {"green", "red"}}});
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->item()->value("color"), "green");
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 1);

        // item not present
        sourceModel.reset({{"key", {1, 2}}, {"color", {"red", "blue"}}});
        QCOMPARE(testObject->row(), -1);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QCOMPARE(testObject->roles(), {});
        QCOMPARE(testObject->item()->value("key"), {});
        QCOMPARE(testObject->item()->value("color"), {});
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 2);

        // still not present, nothing changes
        sourceModel.resetAndClear();
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 2);

        // present again
        sourceModel.reset({{"key", {1, 3}}, {"color", {"red", "white"}}});
        QCOMPARE(testObject->row(), 1);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->item()->value("color"), "white");
    }

    void itemCachedOnSourceModelResetTest()
    {
        QScopedPointer object {new QObject()};
        object->setProperty("color", "red");
        QScopedPointer subModel {new TestModel({{"key", {1}}, {"color", {"red"}}})};

        TestModel sourceModel({{"key", {1, 2}},
                               {"item", {QVariant::fromValue(object.data()), {}}},
                               {"subModel", {QVariant::fromValue(subModel.data()), {}}}});

        testObject->setProperty("cacheOnRemoval", true);
        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 1);

        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);

        // item still present, objects are not replaced with snapshots
        sourceModel.reset();
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QCOMPARE(testObject->item()->value("item"), QVariant::fromValue(object.data()));
        QCOMPARE(testObject->item()->value("subModel"), QVariant::fromValue(subModel.data()));

        // item not present, objects are deleted between the reset signals
        connect(&sourceModel, &QAbstractItemModel::modelAboutToBeReset, this, [&] {
            object.reset();
            subModel.reset();
        });
        sourceModel.resetAndClear();

        auto verifyCached = [&] {
            QCOMPARE(testObject->row(), -1);
            QCOMPARE(testObject->available(), true);
            QCOMPARE(testObject->itemRemovedFromModel(), true);
            QCOMPARE(testObject->item()->value("key"), 1);
            QCOMPARE(testObject->item()->value("item").toMap().value("color"), "red");

            auto cached = testObject->item()->value("subModel").value<QAbstractItemModel*>();
            QVERIFY(cached);
            QCOMPARE(cached->rowCount(), 1);
            QCOMPARE(cached->index(0, 0).data(cached->roleNames().key("color")), "red");
        };

        verifyCached();

        // the cached item is kept on the next reset
        sourceModel.resetAndClear();
        verifyCached();

        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);

        // present again, with different roles
        sourceModel.reset({{"key", {1}}, {"color", {"white"}}});
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QCOMPARE(testObject->item()->value("color"), "white");
        QVERIFY(!testObject->item()->contains("subModel"));
    }

    void sourceModelRowsInsertedTest()
    {
        QQmlEngine engine;
        ListModelWrapper sourceModel(
            engine, QJsonArray{QJsonObject{{"key", 1}, {"color", "red"}}, QJsonObject{{"key", 2}, {"color", "blue"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(sourceModel.model())),
                 true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");

        // inserting a new row -> only the row should change
        sourceModel.insert(0, QJsonObject{{"key", 3}, {"color", "green"}});

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 2);

        QCOMPARE(testObject->row(), 1);
        QCOMPARE(rowProperty.read(testObject), 1);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");

        // update the filter to invalidate the item and then insert a new row that's a match
        QCOMPARE(valueProperty.write(testObject, 4), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 2);
        QCOMPARE(itemChangedSpy.count(), 2);
        QCOMPARE(availableChangedSpy.count(), 2);
        QCOMPARE(rolesChangedSpy.count(), 2);
        QCOMPARE(rowChangedSpy.count(), 3);

        QCOMPARE(testObject->row(), -1);
        QCOMPARE(rowProperty.read(testObject), -1);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.read(testObject), false);
        QCOMPARE(testObject->roles().size(), 0);

        QCOMPARE(testObject->item()->value("key"), {});

        sourceModel.insert(0, QJsonObject{{"key", 4}, {"color", "yellow"}});
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 4);
        QCOMPARE(testObject->item()->value("color"), "yellow");

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 2);
        QCOMPARE(itemChangedSpy.count(), 3);
        QCOMPARE(availableChangedSpy.count(), 3);
        QCOMPARE(rolesChangedSpy.count(), 3);
        QCOMPARE(rowChangedSpy.count(), 4);
    }

    void sourceModelRowsRemovedTest()
    {
        QQmlEngine engine;
        ListModelWrapper sourceModel(engine,
                                     QJsonArray{QJsonObject{{"key", 1}, {"color", "red"}},
                                                QJsonObject{{"key", 2}, {"color", "blue"}},
                                                QJsonObject{{"key", 3}, {"color", "green"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(sourceModel.model())),
                 true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 1);

        // removing a row that is not a match -> nothing should change
        sourceModel.remove(1);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");

        // remove the matching row
        sourceModel.remove(0);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 2);
        QCOMPARE(availableChangedSpy.count(), 2);
        QCOMPARE(rolesChangedSpy.count(), 2);
        QCOMPARE(rowChangedSpy.count(), 2);

        QCOMPARE(testObject->row(), -1);
        QCOMPARE(rowProperty.read(testObject), -1);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.read(testObject), false);
        QCOMPARE(testObject->roles().size(), 0);

        QCOMPARE(testObject->item()->value("key"), {});
    }

    void sourceModelDataChangedTest()
    {
        QQmlEngine engine;
        ListModelWrapper sourceModel(engine,
                                     QJsonArray{QJsonObject{{"key", 1}, {"color", "red"}},
                                                QJsonObject{{"key", 2}, {"color", "blue"}},
                                                QJsonObject{{"key", 3}, {"color", "green"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(sourceModel.model())),
                 true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");

        // update the matching row with new data -> no API signals expected; Only the item should be updated
        QSignalSpy itemValueChangedSpy(testObject->item(), &QQmlPropertyMap::valueChanged);
        sourceModel.setProperty(0, "color", "yellow");

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);
        QCOMPARE(itemValueChangedSpy.count(), 1);
        QCOMPARE(itemValueChangedSpy.at(0).at(0).toString(), "color");
        QCOMPARE(itemValueChangedSpy.at(0).at(1).toString(), "yellow");

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "yellow");
    }

    void keyMovedToOtherRowOnDataChangedTest_data()
    {
        QTest::addColumn<QList<int>>("keys");
        QTest::addColumn<Ranges>("ranges");
        QTest::addColumn<int>("expectedRow");

        QTest::newRow("single signal, to row before") << QList{3, 2, 1, 4} << Ranges{{0, 3}} << 0;
        QTest::newRow("single signal, to row after") << QList{1, 2, 4, 3} << Ranges{{2, 3}} << 3;
        QTest::newRow("gained first, then lost") << QList{3, 2, 1, 4} << Ranges{{0, 0}, {2, 2}} << 0;
        QTest::newRow("lost first, then gained") << QList{3, 2, 1, 4} << Ranges{{2, 2}, {0, 0}} << 0;
        QTest::newRow("lost") << QList{1, 2, 5, 4} << Ranges{{0, 3}} << -1;
    }

    void keyMovedToOtherRowOnDataChangedTest()
    {
        QFETCH(QList<int>, keys);
        QFETCH(const Ranges, ranges);
        QFETCH(int, expectedRow);

        // values are overwritten in place, with one signal for many rows
        struct Model : QAbstractListModel
        {
            QList<int> keys{1, 2, 3, 4};

            int rowCount(const QModelIndex& parent = {}) const override
            {
                return parent.isValid() ? 0 : keys.size();
            }

            QHash<int, QByteArray> roleNames() const override
            {
                return {{0, "key"}, {1, "name"}};
            }

            QVariant data(const QModelIndex& index, int role) const override
            {
                const auto key = keys.at(index.row());
                return role == 0 ? QVariant(key) : QVariant(QString("name %1").arg(key));
            }
        } sourceModel;

        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 3);
        QCOMPARE(testObject->row(), 2);

        for (const auto& [first, last] : ranges)
        {
            for (int i = first; i <= last; i++)
                sourceModel.keys[i] = keys[i];

            emit sourceModel.dataChanged(sourceModel.index(first), sourceModel.index(last));
        }

        const bool present = expectedRow != -1;

        QCOMPARE(testObject->row(), expectedRow);
        QCOMPARE(testObject->available(), present);
        QCOMPARE(testObject->item()->value("key"), present ? QVariant(3) : QVariant());
        QCOMPARE(testObject->item()->value("name"), present ? QVariant("name 3") : QVariant());
    }

    void unrelatedChangesDontReadSourceTest()
    {
        struct Model : TestModel
        {
            using TestModel::TestModel;
            mutable int dataCalls = 0;
            mutable int roleNamesCalls = 0;

            QVariant data(const QModelIndex& index, int role) const override
            {
                dataCalls++;
                return TestModel::data(index, role);
            }

            QHash<int, QByteArray> roleNames() const override
            {
                roleNamesCalls++;
                return TestModel::roleNames();
            }
        } sourceModel({{"key", {1, 2, 3, 4}}, {"color", {"red", "blue", "green", "white"}}});

        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 2);
        QCOMPARE(testObject->row(), 1);

        // change of other row
        sourceModel.dataCalls = 0;
        sourceModel.roleNamesCalls = 0;
        emit sourceModel.dataChanged(sourceModel.index(2), sourceModel.index(3));
        emit sourceModel.dataChanged(sourceModel.index(0), sourceModel.index(0));
        QCOMPARE(sourceModel.dataCalls, 0);
        QCOMPARE(sourceModel.roleNamesCalls, 0);

        // only the inserted row is checked if the item is not present
        testObject->setProperty("value", 10);
        QCOMPARE(testObject->available(), false);

        sourceModel.dataCalls = 0;
        sourceModel.insert(2, {5, "black"});
        QCOMPARE(sourceModel.dataCalls, 1);

        sourceModel.insert(2, {10, "yellow"});
        QCOMPARE(testObject->row(), 2);
        QCOMPARE(testObject->item()->value("color"), "yellow");
    }

    void sourceModelLayoutChangedTest()
    {
        TestModel sourceModel({{"key", {1, 2, 3}}, {"color", {"red", "blue", "green"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(&sourceModel)), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");

        // update the layout -> only the row should change
        sourceModel.invert();

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 2);

        QCOMPARE(testObject->row(), 2);
        QCOMPARE(rowProperty.read(testObject), 2);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");
    }

    void rowsAddedOnLayoutChangedTest()
    {
        // mimics SortFilterProxyModel exposing rows on component completion
        struct Model : TestModel
        {
            using TestModel::TestModel;
            int count = 0;

            int rowCount(const QModelIndex& parent = {}) const override
            {
                return qMin(count, TestModel::rowCount(parent));
            }

            void setCount(int newCount)
            {
                emit layoutAboutToBeChanged();
                count = newCount;

                const auto indexes = persistentIndexList();
                for (const auto& index : indexes)
                    if (index.row() >= count)
                        changePersistentIndex(index, {});

                emit layoutChanged();
            }
        } sourceModel({{"key", {1, 2, 3}}, {"color", {"red", "blue", "green"}}});

        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 2);
        QCOMPARE(testObject->available(), false);

        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);

        // the item is still not present
        sourceModel.setCount(1);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(itemChangedSpy.count(), 0);

        sourceModel.setCount(3);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->row(), 1);
        QCOMPARE(testObject->item()->value("color"), "blue");

        sourceModel.setCount(1);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(testObject->row(), -1);
        QCOMPARE(testObject->item()->value("color"), {});
    }

    void cachedItemIsKeptOnLayoutChangedTest()
    {
        TestModel sourceModel({{"key", {1, 2, 3}}, {"color", {"red", "blue", "green"}}});

        testObject->setProperty("cacheOnRemoval", true);
        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 2);

        sourceModel.remove(1);
        QCOMPARE(testObject->itemRemovedFromModel(), true);

        sourceModel.invert();
        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->itemRemovedFromModel(), true);
        QCOMPARE(testObject->row(), -1);
        QCOMPARE(testObject->item()->value("color"), "blue");
    }

    void cacheOnSourceRemovalTest()
    {
        QScopedPointer qObject1 {new QObject()};
        qObject1->setProperty("key", 1);
        qObject1->setProperty("color", "red");

        QScopedPointer qObject2 {new QObject()};
        qObject2->setProperty("key", 2);
        qObject2->setProperty("color", "blue");

        QScopedPointer qObject3 {new QObject()};
        qObject3->setProperty("key", 3);
        qObject3->setProperty("color", "green");

        QScopedPointer subModel1 {new TestModel({{"key", {1}}, {"color", {"red"}}})};
        QScopedPointer subModel2 {new TestModel({{"key", {2}}, {"color", {"blue"}}})};
        QScopedPointer subModel3 {new TestModel({{"key", {3}}, {"color", {"green"}}})};

        TestModel sourceModel(
            {{"key", {1, 2, 3}},
             {"color", {"red", "blue", "green"}},
             {"item", {QVariant::fromValue(qObject1.data()),
                       QVariant::fromValue(qObject2.data()),
                       QVariant::fromValue(qObject3.data())}},
             {"subModel",
              {QVariant::fromValue(subModel1.data()),
               QVariant::fromValue(subModel2.data()),
               QVariant::fromValue(subModel3.data())}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(&sourceModel)), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 4);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");
        QCOMPARE(testObject->item()->value("item"), QVariant::fromValue(qObject1.data()));

        QSignalSpy cacheOnRemovalChangedSpy(testObject, &ModelEntry::cacheOnRemovalChanged);
        QSignalSpy itemRemovedFromModelSpy(testObject, &ModelEntry::itemRemovedFromModelChanged);

        QCOMPARE(cacheOnRemovalProperty.read(testObject), false);
        QCOMPARE(cacheOnRemovalProperty.write(testObject, true), true);
        QCOMPARE(cacheOnRemovalProperty.read(testObject), true);
        QCOMPARE(itemRemovedFromCacheProperty.read(testObject), false);
        QCOMPARE(cacheOnRemovalChangedSpy.count(), 1);
        QCOMPARE(itemRemovedFromModelSpy.count(), 0);

        // remove the item in the source model -> the item should still be valid
        sourceModel.remove(0);
        qObject1.reset();
        subModel1.reset();

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 2);

        QCOMPARE(cacheOnRemovalChangedSpy.count(), 1);
        QCOMPARE(itemRemovedFromModelSpy.count(), 1);
        QCOMPARE(itemRemovedFromCacheProperty.read(testObject), true);
        QCOMPARE(testObject->row(), -1);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");
        QCOMPARE(testObject->item()->value("item").toMap().value("key"), 1);
        QCOMPARE(testObject->item()->value("item").toMap().value("color"), "red");

        auto cachedSubModel = testObject->item()->value("subModel").value<QAbstractItemModel*>();
        QVERIFY(cachedSubModel != nullptr);
        QCOMPARE(cachedSubModel->data(cachedSubModel->index(0, 0), cachedSubModel->roleNames().key("key")), 1);
        QCOMPARE(cachedSubModel->data(cachedSubModel->index(0, 0), cachedSubModel->roleNames().key("color")), "red");

        // change filter to match an existing row
        QCOMPARE(valueProperty.write(testObject, 2), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 2);
        QCOMPARE(itemChangedSpy.count(), 2);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowChangedSpy.count(), 3);

        QCOMPARE(cacheOnRemovalChangedSpy.count(), 1);
        QCOMPARE(itemRemovedFromModelSpy.count(), 2);
        QCOMPARE(itemRemovedFromCacheProperty.read(testObject), false);
        QCOMPARE(testObject->row(), 0);

        QCOMPARE(testObject->item()->value("key"), 2);
        QCOMPARE(testObject->item()->value("color"), "blue");

        // disable cache on removal and delete the row -> the item should be invalidated
        sourceModel.remove(0);
        QCOMPARE(itemRemovedFromModelSpy.count(), 3);
        QCOMPARE(itemRemovedFromCacheProperty.read(testObject), true);

        QCOMPARE(cacheOnRemovalProperty.write(testObject, false), true);
        QCOMPARE(cacheOnRemovalProperty.read(testObject), false);

        QCOMPARE(cacheOnRemovalChangedSpy.count(), 2);
        QCOMPARE(itemRemovedFromModelSpy.count(), 4);
        QCOMPARE(availableChangedSpy.count(), 2);

        QCOMPARE(testObject->available(), false);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QCOMPARE(itemRemovedFromCacheProperty.read(testObject), false);

        QCOMPARE(availableProperty.read(testObject), false);
        QCOMPARE(testObject->item()->value("key"), {});
        QCOMPARE(testObject->item()->value("color"), {});
    }

    void cachedItemOnModelReset()
    {
        auto qObject1 = new QObject(this);
        qObject1->setProperty("key", 1);
        qObject1->setProperty("color", "red");

        auto qObject2 = new QObject(this);
        qObject2->setProperty("key", 2);
        qObject2->setProperty("color", "blue");

        auto qObject3 = new QObject(this);
        qObject3->setProperty("key", 3);
        qObject3->setProperty("color", "green");

        auto subModel1 = new TestModel({{"key", {1}}, {"color", {"red"}}});
        auto subModel2 = new TestModel({{"key", {2}}, {"color", {"blue"}}});
        auto subModel3 = new TestModel({{"key", {3}}, {"color", {"green"}}});

        TestModel sourceModel(
            {{"key", {1, 2, 3}},
             {"color", {"red", "blue", "green"}},
             {"item", {QVariant::fromValue(qObject1), QVariant::fromValue(qObject2), QVariant::fromValue(qObject3)}},
             {"subModel",
              {QVariant::fromValue(subModel1), QVariant::fromValue(subModel2), QVariant::fromValue(subModel3)}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(&sourceModel)), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        // setting the cache on removal flag
        QCOMPARE(cacheOnRemovalProperty.write(testObject, true), true);

        TestModel sourceModel2(
            {{"key", {4, 2, 3}},
             {"color", {"red", "blue", "green"}},
             {"item", {QVariant::fromValue(qObject1), QVariant::fromValue(qObject2), QVariant::fromValue(qObject3)}},
             {"subModel",
              {QVariant::fromValue(subModel1), QVariant::fromValue(subModel2), QVariant::fromValue(subModel3)}}});

        // set another model without a matching row
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(&sourceModel2)), true);

        QCOMPARE(sourceModelChangedSpy.count(), 2);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 2);
        QCOMPARE(availableChangedSpy.count(), 2);

        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.read(testObject), false);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QCOMPARE(itemRemovedFromCacheProperty.read(testObject), false);
        QCOMPARE(testObject->item()->value("key"), {});
        QCOMPARE(testObject->item()->value("color"), {});

        // match a row
        QCOMPARE(valueProperty.write(testObject, 2), true);
        // delete the row
        sourceModel2.remove(1);

        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->itemRemovedFromModel(), true);
        QCOMPARE(itemRemovedFromCacheProperty.read(testObject), true);
        QCOMPARE(testObject->item()->value("key"), 2);
        QCOMPARE(testObject->item()->value("color"), "blue");

        // insert the row back
        sourceModel2.insert(1, {2, "red", QVariant::fromValue(qObject2), QVariant::fromValue(subModel2)});

        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QCOMPARE(itemRemovedFromCacheProperty.read(testObject), false);
        QCOMPARE(testObject->item()->value("key"), 2);
        QCOMPARE(testObject->item()->value("color"), "red");
    }

    void keyValueFilterTest()
    {
        TestModel sourceModel({{"key", {1, 2, 3}}, {"color", {"red", "blue", "green"}}});

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy keyChangedSpy(testObject, &ModelEntry::keyChanged);
        QSignalSpy valueChangedSpy(testObject, &ModelEntry::valueChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        QSignalSpy rowChangedSpy(testObject, &ModelEntry::rowChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(&sourceModel)), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 0);
        QCOMPARE(valueChangedSpy.count(), 0);
        QCOMPARE(itemChangedSpy.count(), 0);
        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rolesChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, {"key"}), true);
        QCOMPARE(valueProperty.write(testObject, QVariant::fromValue(1)), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(rolesChangedSpy.count(), 1);
        QCOMPARE(rowChangedSpy.count(), 1);

        QCOMPARE(testObject->row(), 0);
        QCOMPARE(rowProperty.read(testObject), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");

        QCOMPARE(testObject->key(), "key");
        QCOMPARE(testObject->value(), 1);

        // update the key -> the item should be invalidated
        QCOMPARE(keyProperty.write(testObject, "color"), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 2);
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 2);
        QCOMPARE(availableChangedSpy.count(), 2);
        QCOMPARE(rolesChangedSpy.count(), 2);
        QCOMPARE(rowChangedSpy.count(), 2);

        QCOMPARE(testObject->row(), -1);
        QCOMPARE(rowProperty.read(testObject), -1);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.read(testObject), false);
        QCOMPARE(testObject->roles().size(), 0);

        QCOMPARE(testObject->item()->value("key"), {});
        QCOMPARE(testObject->item()->value("color"), {});

        QCOMPARE(valueProperty.write(testObject, "blue"), true);

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(keyChangedSpy.count(), 2);
        QCOMPARE(valueChangedSpy.count(), 2);
        QCOMPARE(itemChangedSpy.count(), 3);
        QCOMPARE(availableChangedSpy.count(), 3);
        QCOMPARE(rolesChangedSpy.count(), 3);
        QCOMPARE(rowChangedSpy.count(), 3);

        QCOMPARE(testObject->row(), 1);
        QCOMPARE(rowProperty.read(testObject), 1);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);
        QCOMPARE(testObject->roles().size(), 2);
    }

    void signalOrderTest()
    {
        TestModel sourceModel({{"key", {1, 2, 3}}, {"color", {"red", "blue", "green"}}});

        QSignalSpy availableChangedSpy(testObject, &ModelEntry::availableChanged);
        auto availableChangeConnection = connect(testObject, &ModelEntry::availableChanged, this, [this]() {
            // when the available signal is emmitted, the item should still be valid
            // inital state -> available = false
            // setting the source model -> available = true. In this case the item should be valid before available is emmitted
            // setting the filter -> available = false. In this case the item should be invalidated after available is set to false
            QCOMPARE(testObject->item()->isEmpty(), false);
            QCOMPARE(testObject->roles().size(), 2);
            QVERIFY(testObject->item()->value("key") != QVariant{});
            if(testObject->available())
                QCOMPARE(testObject->row(), 0);
            else
                QCOMPARE(testObject->row(), -1);
        });

        auto itemChangedConnection = connect(testObject, &ModelEntry::itemChanged, this, [this]() {
            // roles should be available after the item is changed
            QCOMPARE(testObject->roles().size(), 0);
            QVERIFY(testObject->item()->value("key") != QVariant{});
        });

        auto rolesChangedConnection = connect(testObject, &ModelEntry::rolesChanged, this, [this]() {
            // the item should be afailable when the roles are set
            QCOMPARE(testObject->roles().size(), 2);
            QVERIFY(testObject->item()->value("key") != QVariant{});
        });

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(&sourceModel)), true);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);
        
        QCOMPARE(availableChangedSpy.count(), 1);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(availableProperty.read(testObject), true);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");

        disconnect(itemChangedConnection);
        disconnect(rolesChangedConnection);

        itemChangedConnection = connect(testObject, &ModelEntry::itemChanged, this, [this]() {
            // roles should be invalidated before the item is invalidated
            QCOMPARE(rolesProperty.read(testObject).toStringList().size(), 0);
            QVERIFY(modelItemProperty.read(testObject) != QVariant{});
        });

        rolesChangedConnection = connect(testObject, &ModelEntry::rolesChanged, this, [this]() {
            // the item should be invalid when the roles are invalid
            QCOMPARE(testObject->roles().size(), 0);
            QVERIFY(testObject->item()->value("key") == QVariant{});
        });

        QCOMPARE(keyProperty.write(testObject, "color"), true);

        QCOMPARE(availableChangedSpy.count(), 2);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(availableProperty.read(testObject), false);

        QCOMPARE(testObject->item()->value("key"), {});
        QCOMPARE(testObject->item()->value("color"), {});
    }

    void itemSignalsTest()
    {
        // Testing the signals of the item object
        // Expected:
        // 1. changes in model role values produce valueChanged signals only for the roles that changed
        // 2. changes in the model role used for filtering should produce itemChanged signals and no valueChanged signals

        QQmlEngine engine;
        ListModelWrapper sourceModel(
            engine, QJsonArray{QJsonObject{{"key", 1}, {"color", "red"}, {"size", "small"}}, QJsonObject{{"key", 2}, {"color", "blue"}, {"size", "medium"}}});

        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(sourceModel.model())),
                 true);
        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(itemChangedSpy.count(), 1);

        QSignalSpy valueChangedSpy(testObject->item(), &QQmlPropertyMap::valueChanged);

        // change the value of the item
        sourceModel.setProperty(0, "color", "yellow");
        QCOMPARE(valueChangedSpy.count(), 1);
        QCOMPARE(valueChangedSpy.at(0).at(0).toString(), "color");
        QCOMPARE(valueChangedSpy.at(0).at(1).toString(), "yellow");

        sourceModel.setProperty(0, "size", "large");
        QCOMPARE(valueChangedSpy.count(), 2);
        QCOMPARE(valueChangedSpy.at(1).at(0).toString(), "size");
        QCOMPARE(valueChangedSpy.at(1).at(1).toString(), "large");

        // change the filter to the second item
        QCOMPARE(valueProperty.write(testObject, 2), true);
        QCOMPARE(itemChangedSpy.count(), 2);
        QCOMPARE(valueChangedSpy.count(), 2);
    }

    void notAllowedRoleNameTest()
    {
        // "keys" is rejected by QQmlPropertyMap, other roles should not be affected
        TestModel sourceModel({{"key", {1, 2}}, {"keys", {"a", "b"}}, {"color", {"red", "blue"}}});

        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 2);

        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->item()->value("key"), 2);
        QCOMPARE(testObject->item()->value("color"), "blue");
        QVERIFY(!testObject->item()->contains("keys"));

        // update of a single role and of all roles
        sourceModel.update(1, 2, "green");
        QCOMPARE(testObject->item()->value("color"), "green");

        sourceModel.reset({{"key", {2}}, {"keys", {"c"}}, {"color", {"white"}}});
        QCOMPARE(testObject->item()->value("key"), 2);
        QCOMPARE(testObject->item()->value("color"), "white");
    }

    void itemObjectCleanupTest()
    {
        TestModel sourceModel1({{"key", {1, 2, 3}}, {"color", {"red", "blue", "green"}}});
        TestModel sourceModel2({{"key", {1, 2, 3}}, {"other_color", {"red", "blue", "green"}}});

        // setting the initial source model
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(&sourceModel1)), true);

        // setting the filter
        QCOMPARE(keyProperty.write(testObject, "key"), true);
        QCOMPARE(valueProperty.write(testObject, 1), true);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), "red");

        auto itemObj = testObject->item();
        QSignalSpy deletedSpy(itemObj, &QObject::destroyed);

        // set another source model with different roles
        QCOMPARE(sourceModelProperty.write(testObject, QVariant::fromValue<QAbstractItemModel*>(&sourceModel2)), true);

        QCOMPARE(testObject->item()->value("key"), 1);
        QCOMPARE(testObject->item()->value("color"), {});
        QCOMPARE(testObject->item()->value("other_color"), "red");

        // the item object should be destroyed
        QCOMPARE(deletedSpy.count(), 1);
    }

    void duplicatedKeyRowRemovedTest_data()
    {
        QTest::addColumn<bool>("cacheOnRemoval");

        QTest::newRow("no cache") << false;
        QTest::newRow("cache") << true;
    }

    void duplicatedKeyRowRemovedTest()
    {
        QFETCH(bool, cacheOnRemoval);

        TestModel sourceModel({{"key", {1, 2, 2}}, {"color", {"red", "blue", "green"}}});

        testObject->setProperty("cacheOnRemoval", cacheOnRemoval);
        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 2);
        QCOMPARE(testObject->row(), 1);

        // the next row with that key is used
        sourceModel.remove(1);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QCOMPARE(testObject->row(), 1);
        QCOMPARE(testObject->item()->value("color"), "green");

        sourceModel.insert(0, {5, "black"});
        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->row(), 2);

        sourceModel.remove(2);
        QCOMPARE(testObject->available(), cacheOnRemoval);
        QCOMPARE(testObject->itemRemovedFromModel(), cacheOnRemoval);
        QCOMPARE(testObject->row(), -1);
    }

    void rolesOfItemAccessedBeforeAvailableTest()
    {
        TestModel sourceModel({{"key", {1, 2}}, {"color", {"red", "blue"}}});

        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 3);
        QCOMPARE(testObject->available(), false);

        // QQmlPropertyMap does it when a missing property is used in a binding
        testObject->item()->insert("key", {});
        testObject->item()->insert("color", {});

        QSignalSpy rolesChangedSpy(testObject, &ModelEntry::rolesChanged);
        testObject->setProperty("value", 2);

        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->item()->value("color"), "blue");
        QCOMPARE(rolesChangedSpy.count(), 1);

        auto roles = testObject->roles();
        roles.sort();
        QCOMPARE(roles, QStringList({ "color", "key" }));
    }

    void cachedItemIsDroppedOnKeyOrValueChangeTest()
    {
        TestModel sourceModel({{"key", {1, 2, 3}}, {"color", {"red", "blue", "green"}}});

        testObject->setProperty("cacheOnRemoval", true);
        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 1);

        sourceModel.remove(0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->itemRemovedFromModel(), true);
        QCOMPARE(testObject->item()->value("color"), "red");

        // not present in the model
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);
        testObject->setProperty("value", 4);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QCOMPARE(testObject->row(), -1);
        QVERIFY(testObject->item()->isEmpty());
        QCOMPARE(itemChangedSpy.count(), 1);

        // present in the model
        testObject->setProperty("value", 2);
        sourceModel.remove(0);
        QCOMPARE(testObject->itemRemovedFromModel(), true);
        QCOMPARE(testObject->item()->value("color"), "blue");

        testObject->setProperty("value", 3);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QCOMPARE(testObject->row(), 0);
        QCOMPARE(testObject->item()->value("color"), "green");

        // other key
        sourceModel.remove(0);
        QCOMPARE(testObject->itemRemovedFromModel(), true);

        testObject->setProperty("key", "color");
        QCOMPARE(testObject->available(), false);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QVERIFY(testObject->item()->isEmpty());
    }

    void sourceModelDestroyedTest_data()
    {
        QTest::addColumn<bool>("cached");

        QTest::newRow("present") << false;
        QTest::newRow("cached") << true;
    }

    void sourceModelDestroyedTest()
    {
        QFETCH(bool, cached);

        auto sourceModel = std::make_unique<TestModel>(QList<QPair<QString, QVariantList>> {
            {"key", {1, 2}}, {"color", {"red", "blue"}}});

        testObject->setProperty("cacheOnRemoval", cached);
        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(sourceModel.get()));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 2);

        if (cached)
            sourceModel->remove(1);

        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->itemRemovedFromModel(), cached);

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QSignalSpy itemChangedSpy(testObject, &ModelEntry::itemChanged);

        sourceModel.reset();

        // other users of the source model may be not notified yet
        QCOMPARE(sourceModelChangedSpy.count(), 0);

        QCoreApplication::processEvents();

        QCOMPARE(sourceModelChangedSpy.count(), 1);
        QCOMPARE(itemChangedSpy.count(), 1);
        QCOMPARE(testObject->sourceModel(), nullptr);
        QCOMPARE(testObject->available(), false);
        QCOMPARE(testObject->itemRemovedFromModel(), false);
        QCOMPARE(testObject->row(), -1);
        QCOMPARE(testObject->item()->value("color"), {});
    }

    void sourceModelDestroyedAndReplacedTest()
    {
        const QList<QPair<QString, QVariantList>> data {{"key", {1, 2}}, {"color", {"red", "blue"}}};
        auto sourceModel = std::make_unique<TestModel>(data);
        TestModel sourceModel2(data);

        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(sourceModel.get()));
        testObject->setProperty("key", "key");
        testObject->setProperty("value", 2);

        sourceModel.reset();
        testObject->setProperty("sourceModel", QVariant::fromValue<QAbstractItemModel*>(&sourceModel2));

        QSignalSpy sourceModelChangedSpy(testObject, &ModelEntry::sourceModelChanged);
        QCoreApplication::processEvents();

        QCOMPARE(sourceModelChangedSpy.count(), 0);
        QCOMPARE(testObject->available(), true);
        QCOMPARE(testObject->item()->value("color"), "blue");
    }

    // Only top-level rows of a tree model are tracked
    void nestedRowsTest()
    {
        TreeModel source({ "A", "B", "C" });

        ModelEntry entry;
        entry.setProperty("key", "name");
        entry.setProperty("value", "B");
        entry.setProperty("sourceModel",
                          QVariant::fromValue<QAbstractItemModel*>(&source));

        QCOMPARE(entry.row(), 1);

        QSignalSpy availableChangedSpy(&entry, &ModelEntry::availableChanged);
        QSignalSpy rowChangedSpy(&entry, &ModelEntry::rowChanged);

        // changes within the nested level
        const auto parent = [&source] { return source.index(0, 0); };

        for (int i = 0; i < 6; i++)
            source.insert(QString::number(i), i, parent());

        source.rename("x", source.index(1, 0, parent()));
        source.rename("y", source.index(5, 0, parent()));
        QVERIFY(source.move(0, parent(), 3, parent()));
        source.remove(1, parent());

        QCOMPARE(availableChangedSpy.count(), 0);
        QCOMPARE(rowChangedSpy.count(), 0);
        QCOMPARE(entry.available(), true);
        QCOMPARE(entry.row(), 1);

        // not found by changes of the nested level
        source.remove(1);
        QCOMPARE(entry.available(), false);

        source.insert("D", 1, parent());
        source.insert("B", 2, parent());
        source.rename("B", source.index(1, 0, parent()));
        QCOMPARE(entry.available(), false);

        source.insert("B", 0);
        QCOMPARE(entry.available(), true);
        QCOMPARE(entry.row(), 0);
    }

    // Not supported, content may be outdated until the source is reset
    void movingRowsBetweenLevelsTest()
    {
        TreeModel source({ "A", "B", "C" });

        ModelEntry entry;
        entry.setProperty("key", "name");
        entry.setProperty("value", "B");
        entry.setProperty("sourceModel",
                          QVariant::fromValue<QAbstractItemModel*>(&source));

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(
                                 "ModelEntry: moving rows between the top level .*"));
        QVERIFY(source.move(1, {}, 0, source.index(0, 0)));

        // no crash on further changes
        source.insert("D", 0);
        source.remove(1);
        source.remove(0);

        source.reset();
        QCOMPARE(entry.available(), false);
        QCOMPARE(entry.row(), -1);
    }
};

QTEST_MAIN(TestModelEntry)
#include "tst_ModelEntry.moc"
