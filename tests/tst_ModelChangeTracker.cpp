#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QStringListModel>
#include <QTest>

#include <memory>

#include <qtmodelstoolkit/modelchangetracker.h>

#include <qtmodelstoolkit/testing/testmodel.h>

using namespace qtmt;

class TestModelChangeTracker : public QObject
{
    Q_OBJECT

private slots:
    void initialStateTest()
    {
        ModelChangeTracker tracker;

        QCOMPARE(tracker.model(), nullptr);
        QCOMPARE(tracker.enabled(), true);
        QCOMPARE(tracker.revision(), 0);
    }

    void changesTest()
    {
        TestModel model({
            { "name", { "a", "b", "c", "d" }}
        });

        ModelChangeTracker tracker;
        tracker.setModel(&model);

        QSignalSpy spy(&tracker, &ModelChangeTracker::revisionChanged);

        model.insert(1, { "e" });
        QCOMPARE(tracker.revision(), 1);

        model.remove(0);
        QCOMPARE(tracker.revision(), 2);

        model.update(0, 0, "aa");
        QCOMPARE(tracker.revision(), 3);

        model.invert(); // layoutChanged
        QCOMPARE(tracker.revision(), 4);

        model.reset();
        QCOMPARE(tracker.revision(), 5);

        QCOMPARE(spy.count(), 5);
    }

    void rowsMovedTest()
    {
        QStringListModel model({ "a", "b", "c" });

        ModelChangeTracker tracker;
        tracker.setModel(&model);

        QSignalSpy spy(&model, &QAbstractItemModel::rowsMoved);

        QVERIFY(model.moveRow({}, 0, {}, 2));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(tracker.revision(), 1);
    }

    void resetTest()
    {
        TestModel model({
            { "name", { "a", "b" }}
        });

        ModelChangeTracker tracker;
        tracker.setModel(&model);

        QSignalSpy spy(&tracker, &ModelChangeTracker::revisionChanged);

        tracker.reset();
        QCOMPARE(spy.count(), 0);

        model.remove(0);
        tracker.reset();

        QCOMPARE(tracker.revision(), 0);
        QCOMPARE(spy.count(), 2);

        model.remove(0);
        QCOMPARE(tracker.revision(), 1);
    }

    void enabledTest()
    {
        TestModel model({
            { "name", { "a", "b", "c" }}
        });

        ModelChangeTracker tracker;
        tracker.setModel(&model);

        QSignalSpy spy(&tracker, &ModelChangeTracker::enabledChanged);

        tracker.setEnabled(false);
        tracker.setEnabled(false);
        QCOMPARE(spy.count(), 1);

        model.remove(0);
        QCOMPARE(tracker.revision(), 0);

        tracker.setEnabled(true);
        QCOMPARE(spy.count(), 2);
        QCOMPARE(tracker.revision(), 0);

        model.remove(0);
        QCOMPARE(tracker.revision(), 1);
    }

    void modelReplacedTest()
    {
        TestModel model1({
            { "name", { "a", "b" }}
        });
        TestModel model2({
            { "name", { "a", "b" }}
        });

        ModelChangeTracker tracker;
        tracker.setModel(&model1);

        QSignalSpy spy(&tracker, &ModelChangeTracker::modelChanged);

        tracker.setModel(&model1);
        QCOMPARE(spy.count(), 0);

        tracker.setModel(&model2);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(tracker.model(), &model2);
        QCOMPARE(tracker.revision(), 0);

        model1.remove(0);
        QCOMPARE(tracker.revision(), 0);

        model2.remove(0);
        QCOMPARE(tracker.revision(), 1);

        tracker.setModel(nullptr);
        QCOMPARE(spy.count(), 2);

        model2.remove(0);
        QCOMPARE(tracker.revision(), 1);
    }

    void modelDestroyedTest()
    {
        auto model = std::make_unique<TestModel>(
            QList<QPair<QString, QVariantList>> {{ "name", { "a" }}});

        ModelChangeTracker tracker;
        tracker.setModel(model.get());

        QSignalSpy modelSpy(&tracker, &ModelChangeTracker::modelChanged);
        QSignalSpy revisionSpy(&tracker, &ModelChangeTracker::revisionChanged);

        model.reset();
        QCOMPARE(tracker.model(), nullptr);

        // notified asynchronously
        QCOMPARE(modelSpy.count(), 0);
        QCOMPARE(revisionSpy.count(), 0);

        QCoreApplication::processEvents();

        QCOMPARE(modelSpy.count(), 1);
        QCOMPARE(revisionSpy.count(), 1);
        QCOMPARE(tracker.revision(), 1);
    }

    void modelDestroyedAndReplacedTest()
    {
        auto model1 = std::make_unique<TestModel>(
            QList<QPair<QString, QVariantList>> {{ "name", { "a" }}});
        TestModel model2({
            { "name", { "a", "b" }}
        });

        ModelChangeTracker tracker;
        tracker.setModel(model1.get());

        QSignalSpy spy(&tracker, &ModelChangeTracker::modelChanged);

        model1.reset();
        tracker.setModel(&model2);
        QCoreApplication::processEvents();

        QCOMPARE(spy.count(), 1);
        QCOMPARE(tracker.revision(), 0);

        model2.remove(0);
        QCOMPARE(tracker.revision(), 1);
    }

    void usageInQmlTest()
    {
        QQmlEngine engine;
        TestModel model({
            { "name", { "a", "b" }}
        });
        engine.rootContext()->setContextProperty("source", &model);

        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQml
            import QtModelsToolkit

            ModelChangeTracker {
                id: root

                property bool available: false
                property int handled: 0

                readonly property string first: {
                    revision
                    return model ? ModelQuery.get(model, 0, "name") : ""
                }

                model: available ? source : undefined
                onRevisionChanged: handled++
            }
        )", QUrl());

        QTest::failOnWarning();

        std::unique_ptr<QObject> tracker(component.create());
        QVERIFY2(tracker, qPrintable(component.errorString()));

        QCOMPARE(tracker->property("first"), "");

        tracker->setProperty("available", true);
        QCOMPARE(tracker->property("first"), "a");

        model.update(0, 0, "aa");
        QCOMPARE(tracker->property("first"), "aa");
        QCOMPARE(tracker->property("handled"), 1);

        // undefined is treated the same as null
        tracker->setProperty("available", false);
        QCOMPARE(tracker->property("first"), "");

        model.update(0, 0, "a");
        QCOMPARE(tracker->property("handled"), 1);
    }
};

QTEST_MAIN(TestModelChangeTracker)
#include "tst_ModelChangeTracker.moc"
