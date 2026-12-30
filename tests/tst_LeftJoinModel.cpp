#include <QAbstractItemModelTester>
#include <QDateTime>
#include <QIdentityProxyModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QPoint>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTest>
#include <QSortFilterProxyModel>
#include <QUrl>

#include <memory>

#include <qtmodelstoolkit/leftjoinmodel.h>
#include <qtmodelstoolkit/movablemodel.h>
#include <qtmodelstoolkit/rolesrenamingmodel.h>

#include <qtmodelstoolkit/testing/listmodelwrapper.h>
#include <qtmodelstoolkit/testing/modelsignalsspy.h>
#include <qtmodelstoolkit/testing/persistentindexestester.h>
#include <qtmodelstoolkit/testing/testmodel.h>
#include <qtmodelstoolkit/testing/treemodel.h>

using namespace qtmt;

class TestLeftJoinModel: public QObject
{
    Q_OBJECT

    QQmlEngine engine;

    static constexpr auto overlapWarning =
            "LeftJoinModel: left and right models are changing at the same time. "
            "Models based on the same source model are not supported.";

private slots:

    void emptyModelTest() {
        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
    }

    void initializationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});

        model.setRightModel(&rightModel);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});

        model.setJoinRole("communityId");

        QCOMPARE(model.rowCount(), 2);

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"}, {2, "name"}};
        QCOMPARE(model.roleNames(), roles);
    }

    void collidingRolesTest()
    {
        TestModel leftModel({
           { "name", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});

        model.setRightModel(&rightModel);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});

        QTest::ignoreMessage(QtWarningMsg,
                             "Source models contain conflicting model names: "
                             "\"name\"!");

        model.setJoinRole("communityId");

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});
    }

    void duplicatedRolesTest()
    {
        {
            TestModel leftModel({
               { "name", { "Token 1", "Token 2" }},
               { "name", { "Token 1", "Token 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            TestModel rightModel({
               { "title", { "Community 1", "Community 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            LeftJoinModel model;
            QAbstractItemModelTester tester(&model);

            model.setLeftModel(&leftModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            model.setRightModel(&rightModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            QTest::ignoreMessage(QtWarningMsg,
                                 "Each of the source models must have unique "
                                 "role names!");

            model.setJoinRole("communityId");

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});
        }
        {
            TestModel leftModel({
               { "name", { "Token 1", "Token 2" }},
               { "communityId", { "community_1", "community_2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            TestModel rightModel({
               { "title", { "Community 1", "Community 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            LeftJoinModel model;
            QAbstractItemModelTester tester(&model);

            model.setLeftModel(&leftModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            model.setRightModel(&rightModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            QTest::ignoreMessage(QtWarningMsg,
                                 "Each of the source models must have unique "
                                 "role names!");

            model.setJoinRole("communityId");

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});
        }
        {
            TestModel leftModel({
               { "name", { "Token 1", "Token 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            TestModel rightModel({
               { "title", { "Community 1", "Community 2" }},
               { "title", { "Community 1", "Community 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            LeftJoinModel model;
            QAbstractItemModelTester tester(&model);

            model.setLeftModel(&leftModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            model.setRightModel(&rightModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            QTest::ignoreMessage(QtWarningMsg,
                                 "Each of the source models must have unique "
                                 "role names!");

            model.setJoinRole("communityId");

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});
        }
    }

    void noJoinRoleTest()
    {
        {
            TestModel leftModel({
               { "title", { "Token 1", "Token 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            TestModel rightModel({
               { "name", { "Community 1", "Community 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            LeftJoinModel model;
            QAbstractItemModelTester tester(&model);

            model.setLeftModel(&leftModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            model.setRightModel(&rightModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            QTest::ignoreMessage(QtWarningMsg,
                                 "Both left and right models have to contain "
                                 "join role someRole!");

            model.setJoinRole("someRole");

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});
        }
        {
            TestModel leftModel({
               { "title", { "Token 1", "Token 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            TestModel rightModel({
               { "name", { "Community 1", "Community 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            LeftJoinModel model;
            QAbstractItemModelTester tester(&model);

            model.setLeftModel(&leftModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            model.setRightModel(&rightModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            QTest::ignoreMessage(QtWarningMsg,
                                 "Both left and right models have to contain "
                                 "join role title!");

            model.setJoinRole("title");

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});
        }
        {
            TestModel leftModel({
               { "title", { "Token 1", "Token 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            TestModel rightModel({
               { "name", { "Community 1", "Community 2" }},
               { "communityId", { "community_1", "community_2" }}
            });

            LeftJoinModel model;
            QAbstractItemModelTester tester(&model);

            model.setLeftModel(&leftModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            model.setRightModel(&rightModel);

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});

            QTest::ignoreMessage(QtWarningMsg,
                                 "Both left and right models have to contain "
                                 "join role name!");

            model.setJoinRole("name");

            QCOMPARE(model.rowCount(), 0);
            QCOMPARE(model.roleNames(), {});
        }
    }

    void basicAccesTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "color", { "red", "blue" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));
        QCOMPARE(model.data(model.index(0, 0), 3), QString("red"));
        QCOMPARE(model.data(model.index(1, 0), 3), QString("blue"));
    }

    void changesPropagationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }},
           { "color", { "red", "green" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        {
            QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

            rightModel.update(0, 0, "Community 1 Updated");
            QCOMPARE(dataChangedSpy.count(), 1);

            QCOMPARE(dataChangedSpy.first().at(0), model.index(0, 0));
            QCOMPARE(dataChangedSpy.first().at(1), model.index(0, 0));
            QCOMPARE(dataChangedSpy.first().at(2).value<QVector<int>>(), {2});

            QCOMPARE(model.rowCount(), 2);
            QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
            QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
            QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
            QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
            QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1 Updated"));
            QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));
        }
        {
            QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

            leftModel.update(1, 0, "Token 2 Updated");
            QCOMPARE(dataChangedSpy.count(), 1);

            QCOMPARE(dataChangedSpy.first().at(0), model.index(1, 0));
            QCOMPARE(dataChangedSpy.first().at(1), model.index(1, 0));
            QCOMPARE(dataChangedSpy.first().at(2).value<QVector<int>>(), {0});

            QCOMPARE(model.rowCount(), 2);
            QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
            QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2 Updated"));
            QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
            QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
            QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1 Updated"));
            QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));
        }
    }

    // TODO: cover also move
    void insertRemovePropagationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }},
           { "color", { "red", "green" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);
        QSignalSpy rowsInsertedSpy(&model, &LeftJoinModel::rowsInserted);
        QSignalSpy rowsRemovedSpy(&model, &LeftJoinModel::rowsRemoved);

        leftModel.insert(1, {"Token 1_1", "community_2"});

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 1_1"));
        QCOMPARE(model.data(model.index(2, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(2, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));
        QCOMPARE(model.data(model.index(2, 0), 2), QString("Community 2"));
        QCOMPARE(modelResetSpy.count(), 0);

        leftModel.remove(1);

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));

        QCOMPARE(rowsInsertedSpy.count(), 1);
        QCOMPARE(rowsInsertedSpy.first().at(0), QModelIndex{});
        QCOMPARE(rowsInsertedSpy.first().at(1), 1);
        QCOMPARE(rowsInsertedSpy.first().at(2), 1);

        QCOMPARE(rowsRemovedSpy.count(), 1);
        QCOMPARE(rowsRemovedSpy.first().at(0), QModelIndex{});
        QCOMPARE(rowsRemovedSpy.first().at(1), 1);
        QCOMPARE(rowsRemovedSpy.first().at(2), 1);

        QCOMPARE(modelResetSpy.count(), 0);
    }

    void layoutChangePropagationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }},
           { "color", { "red", "green" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        // register types to avoid warnings regarding signal params
        qRegisterMetaType<QList<QPersistentModelIndex>>();
        qRegisterMetaType<QAbstractItemModel::LayoutChangeHint>();

        QSignalSpy layoutAboutToBeChangedSpy(
                    &model, &LeftJoinModel::layoutAboutToBeChanged);
        QSignalSpy layoutChangedSpy(&model, &LeftJoinModel::layoutChanged);
        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        PersistentIndexesTester indexesTester(&model);
        leftModel.invert();

        QCOMPARE(layoutAboutToBeChangedSpy.count(), 1);
        QCOMPARE(layoutChangedSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 0);

        QVERIFY(indexesTester.compare());

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 2"));

        rightModel.invert();

        QCOMPARE(layoutAboutToBeChangedSpy.count(), 1);
        QCOMPARE(layoutChangedSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 0);

        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 2"));
    }


    void rightModelJoinRoleChangesPropagationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        rightModel.update(1, 1, "community_3");
        QCOMPARE(dataChangedSpy.count(), 1);

        QCOMPARE(dataChangedSpy.first().at(0), model.index(0, 0));
        QCOMPARE(dataChangedSpy.first().at(1), model.index(model.rowCount() - 1, 0));
        QCOMPARE(dataChangedSpy.first().at(2).value<QVector<int>>(), {2});

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), {});
    }

    void rightModelRemovalPropagationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        rightModel.remove(1);
        QCOMPARE(dataChangedSpy.count(), 1);

        QCOMPARE(dataChangedSpy.first().at(0), model.index(1, 0));
        QCOMPARE(dataChangedSpy.first().at(1), model.index(1, 0));
        QCOMPARE(dataChangedSpy.first().at(2).value<QVector<int>>(), {2});

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), {});
    }

    void rightModelAdditionPropagationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2", "Token 3"}},
           { "communityId", { "community_1", "community_2", "community_3" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        rightModel.insert(2, {"Community 3", "community_3"});
        QCOMPARE(dataChangedSpy.count(), 1);

        QCOMPARE(dataChangedSpy.first().at(0), model.index(2, 0));
        QCOMPARE(dataChangedSpy.first().at(1), model.index(2, 0));
        QCOMPARE(dataChangedSpy.first().at(2).value<QVector<int>>(), {2});

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(2, 0), 0), QString("Token 3"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(2, 0), 1), QString("community_3"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));
        QCOMPARE(model.data(model.index(2, 0), 2), QString("Community 3"));
    }

    void leftModelJoinRoleChangesPropagationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2", "Token 3"}},
           { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        leftModel.update(1, 1, "community_1");
        QCOMPARE(dataChangedSpy.count(), 1);

        QCOMPARE(dataChangedSpy.first().at(0), model.index(1, 0));
        QCOMPARE(dataChangedSpy.first().at(1), model.index(1, 0));

        auto changedRoles = dataChangedSpy.first().at(2).value<QVector<int>>();
        QVERIFY(changedRoles.contains(1));
        QVERIFY(changedRoles.contains(2));

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(2, 0), 0), QString("Token 3"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(2, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(2, 0), 2), QString("Community 1"));
    }

    void modelsDeletedBeforeInitializationTest()
    {
        auto leftModel = std::make_unique<TestModel>(
            QList<QPair<QString, QVariantList>>{
                { "title", { "Token 1", "Token 2", "Token 3"}},
                { "communityId", { "community_1", "community_2", "community_1" }}
            });

        auto rightModel = std::make_unique<TestModel>(
            QList<QPair<QString, QVariantList>>{
                { "name", { "Community 1", "Community 2" }},
                { "communityId", { "community_1", "community_2" }}
            });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        model.setLeftModel(leftModel.get());
        model.setRightModel(rightModel.get());

        leftModel.reset();
        rightModel.reset();

        model.setJoinRole("communityId");

        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.data(model.index(0, 0), 0), {});
        QCOMPARE(model.data(model.index(0, 0), 2), {});

        TestModel newLeftModel({
           { "title", { "Token 1", "Token 2", "Token 3"}},
           { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel newRightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        model.setLeftModel(&newLeftModel);
        model.setRightModel(&newRightModel);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(2, 0), 0), QString("Token 3"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(2, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));
        QCOMPARE(model.data(model.index(2, 0), 2), QString("Community 1"));

        QCOMPARE(modelResetSpy.count(), 1);
    }

    void modelsDeletedAfterInitializationTest()
    {
        auto leftModel = std::make_unique<TestModel>(
                    QList<QPair<QString, QVariantList>>{
                        { "title", { "Token 1", "Token 2", "Token 3"}},
                        { "communityId", { "community_1", "community_2", "community_1" }}
                    });

        auto rightModel = std::make_unique<TestModel>(
                    QList<QPair<QString, QVariantList>>{
                        { "name", { "Community 1", "Community 2" }},
                        { "communityId", { "community_1", "community_2" }}
                    });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        model.setLeftModel(leftModel.get());
        model.setRightModel(rightModel.get());

        model.setJoinRole("communityId");

        QCOMPARE(modelResetSpy.count(), 1);

        leftModel.reset();
        rightModel.reset();

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"}, {2, "name"}};
        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.data(model.index(0, 0), 0), {});
        QCOMPARE(model.data(model.index(0, 0), 2), {});

        TestModel newLeftModel({
           { "title", { "Token 1", "Token 2", "Token 3"}},
           { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel newRightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        model.setLeftModel(&newLeftModel);

        QCOMPARE(modelResetSpy.count(), 2);
        QCOMPARE(model.rowCount(), 0);

        model.setRightModel(&newRightModel);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(2, 0), 0), QString("Token 3"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(2, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));
        QCOMPARE(model.data(model.index(2, 0), 2), QString("Community 1"));

        QCOMPARE(modelResetSpy.count(), 3);
    }

    void rightModelDeletedAfterInitializationTest()
    {
        auto leftModel = std::make_unique<TestModel>(
                    QList<QPair<QString, QVariantList>>{
                        { "title", { "Token 1", "Token 2", "Token 3"}},
                        { "communityId", { "community_1", "community_2", "community_1" }}
                    });

        auto rightModel = std::make_unique<TestModel>(
                    QList<QPair<QString, QVariantList>>{
                        { "name", { "Community 1", "Community 2" }},
                        { "communityId", { "community_1", "community_2" }}
                    });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(leftModel.get());
        model.setRightModel(rightModel.get());

        model.setJoinRole("communityId");

        rightModel.reset();

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"}, {2, "name"}};
        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), "Token 1");
        QCOMPARE(model.data(model.index(0, 0), 1), "community_1");
        QCOMPARE(model.data(model.index(0, 0), 2), {});

        TestModel newLeftModel({
           { "title", { "Token 1", "Token 2", "Token 3"}},
           { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel newRightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        model.setRightModel(&newRightModel);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(2, 0), 0), QString("Token 3"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(2, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));
        QCOMPARE(model.data(model.index(2, 0), 2), QString("Community 1"));
    }

    void rightModelChangedWithSameRolesAfterInitializationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2", "Token 3"}},
           { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);

        model.setJoinRole("communityId");

        TestModel newRightModel({
           { "name", { "Community A", "Community B" }},
           { "communityId", { "community_1", "community_2" }}
        });

        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        model.setRightModel(&newRightModel);

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"}, {2, "name"}};
        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(model.rowCount(), 3);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(2, 0), 0), QString("Token 3"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(2, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community A"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community B"));
        QCOMPARE(model.data(model.index(2, 0), 2), QString("Community A"));

        QCOMPARE(modelResetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 1);

        QCOMPARE(dataChangedSpy.first().at(0), model.index(0, 0));
        QCOMPARE(dataChangedSpy.first().at(1), model.index(model.rowCount() - 1, 0));
        QCOMPARE(dataChangedSpy.first().at(2).value<QVector<int>>(), {2});
    }

    void rightModelChangedWithDifferentRolesAfterInitializationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2", "Token 3"}},
           { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);

        model.setJoinRole("communityId");

        TestModel newRightModel({
           { "communityId", { "community_1", "community_2" }},
           { "name", { "Community A", "Community B" }}
        });

        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        model.setRightModel(&newRightModel);

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"}, {3, "name"}};
        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(model.rowCount(), 3);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(2, 0), 0), QString("Token 3"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(2, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(0, 0), 3), QString("Community A"));
        QCOMPARE(model.data(model.index(1, 0), 3), QString("Community B"));
        QCOMPARE(model.data(model.index(2, 0), 3), QString("Community A"));

        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 0);
    }

    void invalidRolesToJoinTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2", "Token 3"}},
           { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }},
           { "other", { "other_1", "other_1" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        QTest::ignoreMessage(
                    QtWarningMsg,
                    "Role to join notExisting not found in the right model!");

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);

        model.setRolesToJoin({ "name", "notExisting" });
        model.setJoinRole("communityId");

        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.rowCount(), 0);
    }

    void rolesToJoinTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2", "Token 3"}},
           { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }},
           { "other", { "other_1", "other_1" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);

        model.setRolesToJoin({ "name" });
        model.setJoinRole("communityId");

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"}, {2, "name"}};

        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(model.rowCount(), 3);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1"));
        QCOMPARE(model.data(model.index(1, 0), 0), QString("Token 2"));
        QCOMPARE(model.data(model.index(2, 0), 0), QString("Token 3"));
        QCOMPARE(model.data(model.index(0, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(1, 0), 1), QString("community_2"));
        QCOMPARE(model.data(model.index(2, 0), 1), QString("community_1"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));
        QCOMPARE(model.data(model.index(2, 0), 2), QString("Community 1"));
    }

    void leftModelChangedToDifferentRolesTest()
    {
        TestModel leftModel({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }},
            { "other", { "other_1", "other_1" }}
        });

        TestModel leftModel2({
            { "title2", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"},
                                     {2, "name"}, {4, "other"}};

        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(model.rowCount(), 3);

        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        model.setRightModel(nullptr);

        QCOMPARE(modelResetSpy.count(), 0);

        model.setLeftModel(&leftModel2);

        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames(), {});

        model.setRightModel(&rightModel);

        QHash<int, QByteArray> newRoles{{0, "title2" }, {1, "communityId"},
                                        {2, "name"}, {4, "other"}};

        QCOMPARE(modelResetSpy.count(), 2);
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.roleNames(), newRoles);
    }

    void noModelResetWhenRolesNotFetchedTest()
    {
        TestModel leftModel({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }},
            { "other", { "other_1", "other_1" }}
        });

        LeftJoinModel model;
        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"},
                                     {2, "name"}, {4, "other"}};

        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(model.rowCount(), 3);

        QCOMPARE(modelResetSpy.count(), 0);
    }

    void deferredLeftModelInitializationTest_data()
    {
        QTest::addColumn<bool>("fetchRoles");
        QTest::newRow("fetch roles") << true;
        QTest::newRow("don't fetch roles") << false;
    }

    void deferredLeftModelInitializationTest()
    {
        QFETCH(bool, fetchRoles);

        TestModel leftModel;

        TestModel rightModel({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }},
            { "other", { "other_1", "other_1" }}
        });

        LeftJoinModel model;
        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(modelResetSpy.count(), 0);

        if (fetchRoles)
            QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.rowCount(), 0);

        leftModel.reset({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        QCOMPARE(modelResetSpy.count(), fetchRoles ? 1 : 0);
        QCOMPARE(model.rowCount(), 3);

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"},
                                     {2, "name"}, {4, "other"}};
        QCOMPARE(model.roleNames(), roles);

        leftModel.insert(1, {"Token 1_1", "community_2"});

        QCOMPARE(modelResetSpy.count(), fetchRoles ? 1 : 0);
        QCOMPARE(model.rowCount(), 4);
    }

    void deferredRightModelInitializationTest_data()
    {
        QTest::addColumn<bool>("fetchRoles");
        QTest::newRow("fetch roles") << true;
        QTest::newRow("don't fetch roles") << false;
    }

    void deferredRightModelInitializationTest()
    {
        QFETCH(bool, fetchRoles);

        TestModel leftModel({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel;

        LeftJoinModel model;
        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(modelResetSpy.count(), 0);
        if (fetchRoles)
            QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.rowCount(), 0);

        rightModel.reset({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }},
            { "other", { "other_1", "other_1" }}
        });

        QCOMPARE(modelResetSpy.count(), fetchRoles ? 1: 0);
        QCOMPARE(model.rowCount(), 3);

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"},
                                     {2, "name"}, {4, "other"}};
        QCOMPARE(model.roleNames(), roles);

        leftModel.insert(1, {"Token 1_1", "community_2"});

        QCOMPARE(modelResetSpy.count(), fetchRoles ? 1: 0);
        QCOMPARE(model.rowCount(), 4);
    }

    void deferredLeftAndRightModelsInitializationTest_data()
    {
        QTest::addColumn<bool>("fetchRoles");
        QTest::newRow("fetch roles") << true;
        QTest::newRow("don't fetch roles") << false;
    }

    void deferredLeftAndRightModelsInitializationTest()
    {
        QFETCH(bool, fetchRoles);

        TestModel leftModel;
        TestModel rightModel;

        LeftJoinModel model;
        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(modelResetSpy.count(), 0);

        if (fetchRoles)
            QCOMPARE(model.roleNames(), {});

        QCOMPARE(model.rowCount(), 0);

        leftModel.reset({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        rightModel.reset({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }},
            { "other", { "other_1", "other_1" }}
        });

        QCOMPARE(modelResetSpy.count(), fetchRoles ? 1 : 0);
        QCOMPARE(model.rowCount(), 3);

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"},
                                     {2, "name"}, {4, "other"}};
        QCOMPARE(model.roleNames(), roles);

        leftModel.insert(1, {"Token 1_1", "community_2"});

        QCOMPARE(modelResetSpy.count(), fetchRoles ? 1 : 0);
        QCOMPARE(model.rowCount(), 4);
    }

    void leftModelResetWithDifferentRolesTest() {
        TestModel leftModel({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }},
            { "other", { "other_1", "other_1" }}
        });

        LeftJoinModel model;
        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(modelResetSpy.count(), 0);

        leftModel.reset({
            { "other_1", { "o1_1", "o1_2" }},
            { "other_2", { "o2_1", "o2_2" }},
            { "communityId", { "community_1", "community_2" }}
        });

        QCOMPARE(modelResetSpy.count(), 1);

        QHash<int, QByteArray> roles{{0, "other_1" }, {1, "other_2"},
                                     {2, "communityId"}, {3, "name"}, {5, "other"}};

        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(model.rowCount(), 2);
    }

    void rightModelResetWithDifferentRolesTest() {
        TestModel leftModel({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }},
            { "other", { "other_1", "other_1" }}
        });

        LeftJoinModel model;
        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(modelResetSpy.count(), 0);

        rightModel.reset({
            { "other_1", { "o1_1", "o1_2" }},
            { "other_2", { "o2_1", "o2_2" }},
            { "communityId", { "community_1", "community_2" }}
        });

        QCOMPARE(modelResetSpy.count(), 1);

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"},
                                     {2, "other_1"}, {3, "other_2"}};

        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(model.rowCount(), 3);
    }

    void changesPropagationAfterRightModelChangedTest_data()
    {
        QTest::addColumn<bool>("throughNull");
        QTest::newRow("directly") << false;
        QTest::newRow("through null") << true;
    }

    void changesPropagationAfterRightModelChangedTest()
    {
        QFETCH(bool, throughNull);

        TestModel leftModel({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }}
        });

        TestModel newRightModel({
            { "name", { "Community A", "Community B" }},
            { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        if (throughNull)
            model.setRightModel(nullptr);

        model.setRightModel(&newRightModel);
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community B"));

        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        newRightModel.update(1, 0, "Community B Updated");
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community B Updated"));

        newRightModel.update(1, 1, "community_3");
        QCOMPARE(dataChangedSpy.count(), 2);
        QCOMPARE(model.data(model.index(1, 0), 2), {});

        newRightModel.append({ "Community C", "community_2" });
        QCOMPARE(dataChangedSpy.count(), 3);
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community C"));

        newRightModel.remove(0);
        QCOMPARE(dataChangedSpy.count(), 4);
        QCOMPARE(model.data(model.index(0, 0), 2), {});

        // previous model is not tracked any more
        rightModel.update(0, 0, "Community 1 Updated");
        QCOMPARE(dataChangedSpy.count(), 4);
    }

    void leftModelResetToNoRolesTest()
    {
        TestModel leftModel({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(model.rowCount(), 3);

        leftModel.reset({});
        QCOMPARE(model.rowCount(), 0);

        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        leftModel.appendAndInitRoles({
            { "title", { "Token 4" }},
            { "communityId", { "community_2" }}
        });

        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 4"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 2"));

        leftModel.append({ "Token 5", "community_1" });
        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 1"));
    }

    void rightModelResetToNoRolesTest()
    {
        TestModel leftModel({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(model.rowCount(), 3);

        rightModel.reset({});
        QCOMPARE(model.rowCount(), 0);

        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);

        rightModel.appendAndInitRoles({
            { "name", { "Community 2" }},
            { "communityId", { "community_2" }}
        });

        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 2), {});
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));

        rightModel.append({ "Community 1", "community_1" });
        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(model.data(model.index(0, 0), 2), QString("Community 1"));
    }

    void sourceChangesWhenNotInitializedTest()
    {
        TestModel leftModel({
            { "title", { "Token 1", "Token 2", "Token 3"}},
            { "communityId", { "community_1", "community_2", "community_1" }}
        });

        TestModel rightModel({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        TestModel emptyModel;
        QSignalSpy modelResetSpy(&model, &LeftJoinModel::modelReset);
        QSignalSpy rowsInsertedSpy(&model, &LeftJoinModel::rowsInserted);
        QSignalSpy rowsRemovedSpy(&model, &LeftJoinModel::rowsRemoved);
        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        // right model without roles, join can't be established
        model.setRightModel(&emptyModel);
        QCOMPARE(modelResetSpy.count(), 1);
        QCOMPARE(model.rowCount(), 0);

        leftModel.append({ "Token 4", "community_2" });
        leftModel.update(0, 0, "Token 1 Updated");
        leftModel.remove(1);

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(rowsInsertedSpy.count(), 0);
        QCOMPARE(rowsRemovedSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 1);

        emptyModel.appendAndInitRoles({
            { "name", { "Community A" }},
            { "communityId", { "community_2" }}
        });

        QCOMPARE(modelResetSpy.count(), 2);
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0, 0), 0), QString("Token 1 Updated"));
        QCOMPARE(model.data(model.index(2, 0), 2), QString("Community A"));

        // the same for the left model
        model.setLeftModel(nullptr);
        QCOMPARE(modelResetSpy.count(), 3);
        QCOMPARE(model.rowCount(), 0);

        emptyModel.append({ "Community B", "community_1" });
        emptyModel.update(0, 0, "Community A Updated");
        emptyModel.remove(0);

        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(modelResetSpy.count(), 3);

        model.setLeftModel(&leftModel);
        QCOMPARE(modelResetSpy.count(), 4);
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community B"));
    }

    void rightModelChangesWithEmptyLeftModelTest()
    {
        TestModel leftModel(QList<QString>{ "title", "communityId" });

        TestModel rightModel({
            { "name", { "Community 1", "Community 2" }},
            { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.roleNames().count(), 3);

        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        rightModel.update(0, 0, "Community 1 Updated");
        rightModel.update(0, 1, "community_3");
        rightModel.append({ "Community 4", "community_4" });
        rightModel.remove(1);

        QCOMPARE(dataChangedSpy.count(), 0);
    }

    void rightModelChangesRangeTest()
    {
        TestModel leftModel({
            { "title", { "T1", "T2", "T3", "T4", "T5" }},
            { "communityId", { "c1", "c2", "c3", "c2", "c4" }}
        });

        TestModel rightModel({
            { "name", { "C1", "C2", "C3" }},
            { "communityId", { "c1", "c2", "c3" }},
            { "color", { "red", "green", "blue" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setRolesToJoin({ "name" });
        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(model.roleNames().value(2), QByteArray("name"));

        QSignalSpy spy(&model, &LeftJoinModel::dataChanged);

        const auto verifyRange = [&](int first, int last) {
            QCOMPARE(spy.count(), 1);
            QCOMPARE(spy.first().at(0), model.index(first, 0));
            QCOMPARE(spy.first().at(1), model.index(last, 0));
            QCOMPARE(spy.first().at(2).value<QVector<int>>(), {2});
            spy.clear();
        };

        // the key used by multiple rows
        rightModel.update(1, 0, "C2 Updated");
        verifyRange(1, 3);
        QCOMPARE(model.data(model.index(3, 0), 2), QString("C2 Updated"));

        // role which is not joined
        rightModel.update(1, 2, "yellow");
        QCOMPARE(spy.count(), 0);

        // not used key
        rightModel.append({ "C5", "c5", "white" });
        rightModel.update(3, 0, "C5 Updated");
        rightModel.remove(3);
        QCOMPARE(spy.count(), 0);

        // key without a match so far, appended and then inserted
        QCOMPARE(model.data(model.index(4, 0), 2), {});
        rightModel.append({ "C4", "c4", "white" });
        verifyRange(4, 4);
        QCOMPARE(model.data(model.index(4, 0), 2), QString("C4"));

        rightModel.remove(3);
        verifyRange(4, 4);
        QCOMPARE(model.data(model.index(4, 0), 2), {});

        rightModel.insert(0, { "C4", "c4", "white" });
        verifyRange(4, 4);
        QCOMPARE(model.data(model.index(4, 0), 2), QString("C4"));
        QCOMPARE(model.data(model.index(0, 0), 2), QString("C1"));

        // changed key
        rightModel.update(1, 1, "c5");
        verifyRange(0, 4);
        QCOMPARE(model.data(model.index(0, 0), 2), {});
    }

    void rightModelOrderChangeTest()
    {
        TestModel leftModel({
            { "title", { "T1", "T2", "T3" }},
            { "communityId", { "c1", "c2", "c3" }}
        });

        TestModel rightModel({
            { "name", { "C1", "C2", "C3" }},
            { "communityId", { "c1", "c2", "c3" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        const auto verify = [&] {
            QCOMPARE(model.data(model.index(0, 0), 2), QString("C1"));
            QCOMPARE(model.data(model.index(1, 0), 2), QString("C2"));
            QCOMPARE(model.data(model.index(2, 0), 2), QString("C3"));
        };

        verify();

        // must be accessible also when the change is in progress
        connect(&rightModel, &TestModel::layoutAboutToBeChanged, this, verify);

        rightModel.invert();
        verify();

        // duplicated key, the first row is used
        rightModel.append({ "C2 second", "c2" });
        verify();

        rightModel.remove(1);
        QCOMPARE(model.data(model.index(1, 0), 2), QString("C2 second"));
    }

    // The first matching row is used so change of the order affects joined values
    // when keys are duplicated.
    void rightModelDuplicatedKeysOrderChangeTest_data()
    {
        QTest::addColumn<bool>("move");
        QTest::addColumn<bool>("readBefore");

        QTest::newRow("move") << true << true;
        QTest::newRow("layout change") << false << true;
        QTest::newRow("move, keys not known") << true << false;
        QTest::newRow("layout change, keys not known") << false << false;
    }

    void rightModelDuplicatedKeysOrderChangeTest()
    {
        QFETCH(bool, move);
        QFETCH(bool, readBefore);

        TestModel leftModel({
            { "title", { "T1", "T2" }},
            { "communityId", { "c1", "c2" }}
        });

        TestModel rightSource({
            { "name", { "C1 first", "C2", "C1 second" }},
            { "communityId", { "c1", "c2", "c1" }}
        });

        MovableModel rightModel;
        rightModel.setSourceModel(&rightSource);

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        if (readBefore)
            QCOMPARE(model.data(model.index(0, 0), 2), QString("C1 first"));

        QSignalSpy movedSpy(&rightModel, &QAbstractItemModel::rowsMoved);
        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        // new value must be already available when notified
        QVariant notifiedValue;
        connect(&model, &LeftJoinModel::dataChanged, this, [&] {
            notifiedValue = model.data(model.index(0, 0), 2);
        });

        if (move)
            rightModel.move(2, 0);
        else
            rightSource.invert();

        QCOMPARE(movedSpy.count(), move ? 1 : 0);
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(dataChangedSpy.at(0).at(0), model.index(0, 0));
        QCOMPARE(dataChangedSpy.at(0).at(1), model.index(1, 0));
        QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(), { 2 });
        QCOMPARE(notifiedValue, QString("C1 second"));
    }

    void rightModelUniqueKeysOrderChangeTest()
    {
        TestModel leftModel({
            { "title", { "T1", "T2" }},
            { "communityId", { "c1", "c2" }}
        });

        TestModel rightModel({
            { "name", { "C1", "C2", "C3" }},
            { "communityId", { "c1", "c2", "c3" }}
        });

        LeftJoinModel model;
        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(model.data(model.index(1, 0), 2), QString("C2"));

        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        // joined values are the same, also when not read between the changes
        rightModel.invert();
        rightModel.invert();
        QCOMPARE(dataChangedSpy.count(), 0);

        // rows may be also removed within a layout change
        rightModel.removeEverySecond();
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(model.rowCount(), 2);

        const auto expected = [&](const QString& key, const QString& name) {
            for (int i = 0; i < rightModel.rowCount(); i++)
                if (rightModel.data(rightModel.index(i, 0), 1) == key)
                    return QVariant(name);
            return QVariant();
        };

        QCOMPARE(model.data(model.index(0, 0), 2), expected("c1", "C1"));
        QCOMPARE(model.data(model.index(1, 0), 2), expected("c2", "C2"));
        QVERIFY(rightModel.rowCount() < 3);
    }

    void keyTypesTest_data()
    {
        QTest::addColumn<QVariantList>("leftKeys");
        QTest::addColumn<QVariantList>("rightKeys");
        QTest::addColumn<bool>("matching");

        const QVariantList ints{ 1, 2, 3 };
        const QVariantList strings{ "1", "2", "3" };
        const QVariantList longs{ qlonglong(1), qlonglong(2), qlonglong(3) };
        const QVariantList doubles{ 1.0, 2.0, 3.0 };
        const QVariantList urls{ QUrl("a:1"), QUrl("a:2"), QUrl("a:3") };
        const QVariantList points{ QPoint(1, 1), QPoint(2, 2), QPoint(3, 3) };
        const QVariantList mixed{ 1, "2", 3.0 };
        const QVariantList uints{ 1u, 2u, 3u };
        const QVariantList ulongs{ qulonglong(1), qulonglong(2), qulonglong(3) };
        const QVariantList floats{ 1.0f, 2.0f, 3.0f };
        const QVariantList enums{ QVariant::fromValue(Qt::AlignLeft),
                    QVariant::fromValue(Qt::AlignRight),
                    QVariant::fromValue(Qt::AlignHCenter) };
        const QVariantList enumInts{ int(Qt::AlignLeft), int(Qt::AlignRight),
                    int(Qt::AlignHCenter) };
        const QVariantList fractions{ 1.5, 2.5, 3.5 };

        constexpr auto big = Q_INT64_C(1) << 60;
        const QVariantList bigLongs{ big, big + 1, big + 2 };
        const QVariantList bigULongs{ quint64(big), quint64(big + 1),
                    quint64(big + 2) };

        const QVariantList negativeLongs{ qint64(-1), qint64(-2), qint64(-3) };
        const QVariantList wrappedULongs{ quint64(-1), quint64(-2), quint64(-3) };

        // 2^53 + 1 is the first integer not representable as double
        constexpr auto limit = Q_INT64_C(1) << 53;
        const QVariantList preciseLongs{ limit + 1, limit + 3, limit + 5 };
        const QVariantList impreciseDoubles{ double(limit), double(limit + 4),
                    double(limit + 8) };

        const auto time = QDateTime::fromSecsSinceEpoch(1000).toUTC();
        const QVariantList utcTimes{ time, time.addSecs(1), time.addSecs(2) };
        const QVariantList offsetTimes{ time.toOffsetFromUtc(7200),
                    time.addSecs(1).toOffsetFromUtc(7200),
                    time.addSecs(2).toOffsetFromUtc(7200) };

        QTest::newRow("int, int") << ints << ints << true;
        QTest::newRow("long long, long long") << longs << longs << true;
        QTest::newRow("string, string") << strings << strings << true;
        QTest::newRow("double, double") << doubles << doubles << true;
        QTest::newRow("url, url") << urls << urls << true;
        QTest::newRow("not convertible to string") << points << points << true;
        QTest::newRow("mixed, mixed") << mixed << mixed << true;

        // numbers are matched regardless of the type
        QTest::newRow("int, long long") << ints << longs << true;
        QTest::newRow("int, unsigned int") << ints << uints << true;
        QTest::newRow("int, unsigned long long") << ints << ulongs << true;
        QTest::newRow("int, double") << ints << doubles << true;
        QTest::newRow("double, int") << doubles << ints << true;
        QTest::newRow("int, float") << ints << floats << true;
        QTest::newRow("int, enum") << enumInts << enums << true;
        QTest::newRow("big long long, big unsigned long long")
                << bigLongs << bigULongs << true;
        QTest::newRow("fractions, fractions") << fractions << fractions << true;

        // different numbers which are equal after conversion
        QTest::newRow("int, fractions") << ints << fractions << false;
        QTest::newRow("negative long long, unsigned long long")
                << negativeLongs << wrappedULongs << false;
        QTest::newRow("long long, double without enough precision")
                << preciseLongs << impreciseDoubles << false;

        // the same moments in different time zones
        QTest::newRow("date time, date time") << utcTimes << offsetTimes << true;

        // values are equal but types differ
        QTest::newRow("int, string") << ints << strings << false;
        QTest::newRow("string, double") << strings << doubles << false;
    }

    void keyTypesTest()
    {
        QFETCH(QVariantList, leftKeys);
        QFETCH(QVariantList, rightKeys);
        QFETCH(bool, matching);

        TestModel leftModel({
            { "title", { "T1", "T2", "T3" }},
            { "key", leftKeys }
        });

        TestModel rightModel({
            { "name", { "N1", "N2" }},
            { "key", { rightKeys[0], rightKeys[1] }}
        });

        LeftJoinModel model;

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("key");

        const auto value = [&model](int row) {
            return model.data(model.index(row, 0), 2);
        };

        const auto expected = [matching](const QString& name) {
            return matching ? QVariant(name) : QVariant();
        };

        QCOMPARE(value(0), expected("N1"));
        QCOMPARE(value(1), expected("N2"));
        QCOMPARE(value(2), {});

        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);
        const auto change = matching ? 1 : 0;

        rightModel.append({ "N3", rightKeys[2] });
        QCOMPARE(dataChangedSpy.count(), change);
        QCOMPARE(value(2), expected("N3"));

        rightModel.update(1, 0, "N2 Updated");
        QCOMPARE(dataChangedSpy.count(), 2 * change);
        QCOMPARE(value(1), expected("N2 Updated"));

        // rows are looked up without the index during the change
        QVariant valueDuringRemoval;
        connect(&rightModel, &QAbstractItemModel::rowsAboutToBeRemoved, this, [&] {
            valueDuringRemoval = value(2);
        });

        rightModel.remove(0);
        QCOMPARE(valueDuringRemoval, expected("N3"));
        QCOMPARE(dataChangedSpy.count(), 3 * change);
        QCOMPARE(value(0), {});
        QCOMPARE(value(2), expected("N3"));
    }

    // "1" and "01" are not equal but both are equal to 1.0 when compared as
    // QVariants. The result can't depend on the order of reading.
    void equalKeysOfDifferentTypesTest()
    {
        TestModel leftModel({
            { "title", { "T1", "T2", "T3" }},
            { "key", { "1", 1.0, "01" }}
        });

        TestModel rightModel({
            { "name", { "N1", "N2" }},
            { "key", { "01", 2 }}
        });

        LeftJoinModel model;
        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("key");

        for (auto row : { 1, 0, 2, 0, 1 })
            QCOMPARE(model.data(model.index(row, 0), 2),
                     row == 2 ? QVariant("N1") : QVariant());
    }

    void rightModelResetContentTest()
    {
        TestModel leftModel({
           { "id", { "1", "2" }},
           { "communityId", { "c1", "c2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "c1", "c2" }}
        });

        LeftJoinModel model;
        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(model.data(model.index(1, 0), 2), QString("Community 2"));

        rightModel.reset({
           { "name", { "C2", "C1" }},
           { "communityId", { "c2", "c1" }}
        });

        QCOMPARE(model.data(model.index(1, 0), 2), QString("C2"));
    }

    void joinRoleSetToSameValueTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QSignalSpy joinRoleSpy(&model, &LeftJoinModel::joinRoleChanged);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(joinRoleSpy.count(), 1);

        // e.g. a binding re-evaluated to the same value
        QTest::failOnWarning(QRegularExpression(".*"));
        model.setJoinRole("communityId");

        QCOMPARE(joinRoleSpy.count(), 1);
        QCOMPARE(model.joinRole(), "communityId");
        QCOMPARE(model.rowCount(), 2);
    }

    void joinRoleChangeTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "title", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        LeftJoinModel model;
        QSignalSpy joinRoleSpy(&model, &LeftJoinModel::joinRoleChanged);

        model.setJoinRole("communityId");

        QTest::ignoreMessage(QtWarningMsg, "Changing join role is not supported!");
        model.setJoinRole("title");

        QCOMPARE(joinRoleSpy.count(), 1);
        QCOMPARE(model.joinRole(), "communityId");
    }

    void rolesToJoinChangedAfterInitializationTest()
    {
        TestModel leftModel({
           { "title", { "Token 1", "Token 2" }},
           { "communityId", { "community_1", "community_2" }}
        });

        TestModel rightModel({
           { "name", { "Community 1", "Community 2" }},
           { "communityId", { "community_1", "community_2" }},
           { "other", { "other_1", "other_2" }}
        });

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);
        QSignalSpy rolesToJoinSpy(&model, &LeftJoinModel::rolesToJoinChanged);

        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setRolesToJoin({ "name" });
        model.setJoinRole("communityId");

        QHash<int, QByteArray> roles{{0, "title" }, {1, "communityId"}, {2, "name"}};
        QCOMPARE(model.roleNames(), roles);
        QCOMPARE(rolesToJoinSpy.count(), 1);

        // the same value, e.g. a re-evaluated binding
        QTest::failOnWarning(QRegularExpression(".*"));
        model.setRolesToJoin({ "name" });
        QCOMPARE(rolesToJoinSpy.count(), 1);

        QTest::ignoreMessage(QtWarningMsg,
            "Changing roles to join after initialization is not supported!");
        model.setRolesToJoin({ "name", "other" });

        QCOMPARE(rolesToJoinSpy.count(), 1);
        QCOMPARE(model.rolesToJoin(), QStringList{ "name" });
        QCOMPARE(model.roleNames(), roles);
    }

    void benchmarkDataAccess()
    {
        const int rowCount = 10000;
        QVariantList leftIds, leftCommunityIds;
        for(int i = 0; i < rowCount; ++i) {
            leftIds << QString("Token %1").arg(i);
            leftCommunityIds << QString("community_%1").arg(i);
        }

        TestModel leftModel({
           { "title", leftIds },
           { "communityId", leftCommunityIds }
        });

        QVariantList rightNames, rightCommunityIds;
        for(int i = 0; i < rowCount; ++i) {
            rightNames << QString("Community %1").arg(i);
            rightCommunityIds << QString("community_%1").arg(i);
        }

        TestModel rightModel({
           { "name", rightNames },
           { "communityId", rightCommunityIds }
        });

        LeftJoinModel model;
        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("communityId");

        QCOMPARE(model.rowCount(), rowCount);

        // Role for 'name' from the right model
        const int nameRole = model.roleNames().key("name");

        QBENCHMARK {
            for (int i = 0; i < 5; ++i) {
                for (int j = 0; j < 1000; ++j) { // Access each item 1000 times
                    int rowIndex = rowCount - j;
                    model.data(model.index(rowIndex, 0), nameRole);
                }
            }
        }
    }

    void rightModelRowsReplacedWithinLayoutChangeTest()
    {
        TestModel leftModel({{ "id", { 1, 2, 3 }}});

        // replaces the last row, the number of rows remains the same
        struct RightModel : TestModel
        {
            using TestModel::TestModel;
            int offset = 0;

            int rowCount(const QModelIndex& parent = {}) const override
            {
                return parent.isValid() ? 0 : 2;
            }

            QVariant data(const QModelIndex& index, int role) const override
            {
                return TestModel::data(createIndex(index.row() * (offset + 1), 0), role);
            }

            void setOffset(int newOffset)
            {
                emit layoutAboutToBeChanged();
                offset = newOffset;
                emit layoutChanged();
            }
        } rightModel({{ "id", { 1, 2, 3 }}, { "title", { "t1", "t2", "t3" }}});

        LeftJoinModel model;
        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("id");

        const auto titles = [&model] {
            QStringList titles;
            for (int i = 0; i < model.rowCount(); i++)
                titles << model.index(i, 0).data(model.roleNames().key("title")).toString();
            return titles;
        };

        QCOMPARE(titles(), QStringList({ "t1", "t2", "" }));

        QSignalSpy dataChangedSpy(&model, &LeftJoinModel::dataChanged);

        rightModel.setOffset(1);
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(titles(), QStringList({ "t1", "", "t3" }));

        // nothing changed
        rightModel.setOffset(1);
        QCOMPARE(dataChangedSpy.count(), 1);
    }

    void rowsAndRolesProvidedByLayoutChangeTest_data()
    {
        QTest::addColumn<bool>("left");

        QTest::newRow("left") << true;
        QTest::newRow("right") << false;
    }

    // SortFilterProxyModel provides rows this way when it's completed
    void rowsAndRolesProvidedByLayoutChangeTest()
    {
        QFETCH(bool, left);

        struct Model : TestModel
        {
            using TestModel::TestModel;
            bool ready = true;

            int rowCount(const QModelIndex& parent = {}) const override
            {
                return ready ? TestModel::rowCount(parent) : 0;
            }

            QHash<int, QByteArray> roleNames() const override
            {
                return ready ? TestModel::roleNames() : QHash<int, QByteArray>();
            }
        };

        Model leftModel({{ "id", { 1, 2 }}, { "name", { "n1", "n2" }}});
        Model rightModel({{ "id", { 1, 2 }}, { "title", { "t1", "t2" }}});

        auto& lateModel = left ? leftModel : rightModel;
        lateModel.ready = false;

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);
        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("id");

        QCOMPARE(model.rowCount(), 0);
        QVERIFY(model.roleNames().isEmpty());

        emit lateModel.layoutAboutToBeChanged();
        lateModel.ready = true;
        emit lateModel.layoutChanged();

        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.roleNames().size(), 3);
        QCOMPARE(model.index(1, 0).data(model.roleNames().key("title")), "t2");
    }

    void leftModelResetWithoutRightModelTest()
    {
        TestModel leftModel({{ "id", { 1, 2 }}, { "name", { "n1", "n2" }}});
        auto rightModel = std::make_unique<TestModel>(
            QList<QPair<QString, QVariantList>> {
                { "id", { 1, 2 }}, { "title", { "t1", "t2" }}
            });
        TestModel rightModel2({{ "id", { 1, 2 }}, { "title", { "t3", "t4" }}});

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);
        model.setLeftModel(&leftModel);
        model.setRightModel(rightModel.get());
        model.setJoinRole("id");

        const auto roleNames = model.roleNames();
        const auto titleRole = roleNames.key("title");

        // rows of the left model remain
        rightModel.reset();
        QCOMPARE(model.rowCount(), 2);

        leftModel.reset({{ "id", { 1, 2, 3 }}, { "name", { "n1", "n2", "n3" }}});
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.roleNames(), roleNames);
        QCOMPARE(model.index(2, 0).data(roleNames.key("name")), "n3");
        QCOMPARE(model.index(0, 0).data(titleRole), {});

        model.setRightModel(&rightModel2);
        QCOMPARE(model.index(0, 0).data(titleRole), "t3");

        // different roles
        model.setRightModel(nullptr);
        leftModel.reset({{ "id", { 1, 2 }}, { "label", { "l1", "l2" }}});
        QCOMPARE(model.rowCount(), 0);

        model.setRightModel(&rightModel2);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.index(1, 0).data(model.roleNames().key("label")), "l2");
        QCOMPARE(model.index(1, 0).data(model.roleNames().key("title")), "t4");
    }

    void initializationDuringLeftModelChangeTest()
    {
        // without roles until the first row is inserted, the right model provides
        // the row when insertion to the left one is not finished yet
        ListModelWrapper source(engine);

        RoleRename rename;
        rename.setFrom("name");
        rename.setTo("rightName");

        RolesRenamingModel rightModel;
        auto mapping = rightModel.mapping();
        mapping.append(&mapping, &rename);
        rightModel.setSourceModel(source);

        // connected as the second one, so it's notified later
        QIdentityProxyModel leftModel;
        leftModel.setSourceModel(source);

        LeftJoinModel model;
        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("key");

        QCOMPARE(model.rowCount(), 0);
        QVERIFY(model.roleNames().isEmpty());

        QSignalSpy resetSpy(&model, &LeftJoinModel::modelReset);
        QSignalSpy insertSpy(&model, &LeftJoinModel::rowsInserted);

        QTest::ignoreMessage(QtWarningMsg, overlapWarning);
        source.append(QJsonArray {
            QJsonObject {{ "key", 1 }, { "name", "n1" }}
        });

        QCOMPARE(resetSpy.count(), 1);
        QCOMPARE(insertSpy.count(), 0);
        QCOMPARE(model.rowCount(), 1);

        const auto roles = model.roleNames();
        QCOMPARE(model.index(0, 0).data(roles.key("name")), "n1");
        QCOMPARE(model.index(0, 0).data(roles.key("rightName")), "n1");
    }

    void overlappingChangesWarningTest()
    {
        TestModel source({{ "id", { 1, 2 }}, { "name", { "n1", "n2" }}});
        TestModel other({{ "id", { 1, 2 }}, { "title", { "t1", "t2" }}});

        RoleRename rename;
        rename.setFrom("name");
        rename.setTo("rightName");

        RolesRenamingModel renamed;
        auto mapping = renamed.mapping();
        mapping.append(&mapping, &rename);
        renamed.setSourceModel(&source);

        LeftJoinModel model;
        model.setLeftModel(&source);
        model.setRightModel(&other);
        model.setJoinRole("id");

        int warnings = 0;
        static int* counter = nullptr;
        counter = &warnings;

        const auto previousHandler = qInstallMessageHandler(
                    [](QtMsgType, const QMessageLogContext&, const QString& msg) {
            if (msg == overlapWarning)
                (*counter)++;
        });
        const auto restoreHandler = qScopeGuard([previousHandler] {
            qInstallMessageHandler(previousHandler);
        });

        // independent models
        source.insert(0, { 3, "n3" });
        other.insert(0, { 3, "t3" });
        source.remove(0);
        other.remove(0);
        QCOMPARE(warnings, 0);

        // common source, reported once
        model.setRightModel(&renamed);
        QCOMPARE(warnings, 0);
        source.insert(0, { 3, "n3" });
        QCOMPARE(warnings, 1);
        source.remove(0);
        QCOMPARE(warnings, 1);
    }

    void leftModelDestroyed()
    {
        auto leftModel = std::make_unique<TestModel>(QList<QPair<QString, QVariantList>> {
            { "id", { 1, 2 }}, { "title", { "t1", "t2" }}
        });
        TestModel rightModel({{ "id", { 1, 2 }}, { "name", { "n1", "n2" }}});

        LeftJoinModel model;
        model.setLeftModel(leftModel.get());
        model.setRightModel(&rightModel);
        model.setJoinRole("id");
        QCOMPARE(model.rowCount(), 2);

        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
        QSignalSpy leftModelChangedSpy(&model, &LeftJoinModel::leftModelChanged);

        leftModel.reset();

        // other users of the source model may be not notified yet
        QCOMPARE(resetSpy.count(), 0);

        QCoreApplication::processEvents();

        QCOMPARE(resetSpy.count(), 1);
        QCOMPARE(leftModelChangedSpy.count(), 1);
        QCOMPARE(model.leftModel(), nullptr);
        QCOMPARE(model.rowCount(), 0);

        TestModel leftModel2({{ "id", { 2 }}, { "title", { "t3" }}});
        model.setLeftModel(&leftModel2);
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.index(0).data(model.roleNames().key("name")), "n2");
    }

    void rightModelDestroyed()
    {
        TestModel leftModel({{ "id", { 1, 2 }}, { "title", { "t1", "t2" }}});
        auto rightModel = std::make_unique<TestModel>(QList<QPair<QString, QVariantList>> {
            { "id", { 1, 2 }}, { "name", { "n1", "n2" }}
        });

        LeftJoinModel model;
        model.setLeftModel(&leftModel);
        model.setRightModel(rightModel.get());
        model.setJoinRole("id");

        const auto nameRole = model.roleNames().key("name");
        QCOMPARE(model.index(1).data(nameRole), "n2");

        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &QAbstractItemModel::dataChanged);
        QSignalSpy rightModelChangedSpy(&model, &LeftJoinModel::rightModelChanged);

        rightModel.reset();
        QCOMPARE(dataChangedSpy.count(), 0);

        QCoreApplication::processEvents();

        QCOMPARE(resetSpy.count(), 0);
        QCOMPARE(rightModelChangedSpy.count(), 1);
        QCOMPARE(dataChangedSpy.count(), 1);
        QCOMPARE(dataChangedSpy.at(0).at(0).toModelIndex(), model.index(0));
        QCOMPARE(dataChangedSpy.at(0).at(1).toModelIndex(), model.index(1));
        QCOMPARE(dataChangedSpy.at(0).at(2).value<QVector<int>>(), { nameRole });

        QCOMPARE(model.rightModel(), nullptr);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.index(1).data(nameRole), {});

        // the model set later is tracked in the same way
        auto rightModel2 = std::make_unique<TestModel>(QList<QPair<QString, QVariantList>> {
            { "id", { 2 }}, { "name", { "n3" }}
        });
        model.setRightModel(rightModel2.get());
        QCOMPARE(model.index(1).data(nameRole), "n3");

        dataChangedSpy.clear();
        rightModel2.reset();
        QCoreApplication::processEvents();
        QCOMPARE(dataChangedSpy.count(), 1);
    }

    void modelsDestroyedBeforeInitialization()
    {
        auto leftModel = std::make_unique<TestModel>(QList<QString>{ "id" });
        auto rightModel = std::make_unique<TestModel>(QList<QString>{ "id" });

        LeftJoinModel model;
        model.setLeftModel(leftModel.get());
        model.setRightModel(rightModel.get());

        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
        QSignalSpy leftModelChangedSpy(&model, &LeftJoinModel::leftModelChanged);
        QSignalSpy rightModelChangedSpy(&model, &LeftJoinModel::rightModelChanged);

        leftModel.reset();
        rightModel.reset();
        QCoreApplication::processEvents();

        QCOMPARE(resetSpy.count(), 0);
        QCOMPARE(leftModelChangedSpy.count(), 1);
        QCOMPARE(rightModelChangedSpy.count(), 1);
    }

    void modelsDestroyedAndReplaced()
    {
        const QList<QPair<QString, QVariantList>> leftData {
            { "id", { 1, 2 }}, { "title", { "t1", "t2" }}
        };
        const QList<QPair<QString, QVariantList>> rightData {
            { "id", { 1, 2 }}, { "name", { "n1", "n2" }}
        };

        auto leftModel = std::make_unique<TestModel>(leftData);
        auto rightModel = std::make_unique<TestModel>(rightData);
        TestModel leftModel2(leftData);
        TestModel rightModel2(rightData);

        LeftJoinModel model;
        model.setLeftModel(leftModel.get());
        model.setRightModel(rightModel.get());
        model.setJoinRole("id");

        leftModel.reset();
        rightModel.reset();
        model.setLeftModel(&leftModel2);
        model.setRightModel(&rightModel2);

        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
        QSignalSpy dataChangedSpy(&model, &QAbstractItemModel::dataChanged);
        QCoreApplication::processEvents();

        QCOMPARE(resetSpy.count(), 0);
        QCOMPARE(dataChangedSpy.count(), 0);
        QCOMPARE(model.rowCount(), 2);
        QCOMPARE(model.index(1).data(model.roleNames().key("name")), "n2");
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

        TestModel rightModel({{ "id", { 1, 2, 3 }}, { "title", { "t1", "t2", "t3" }}});

        LeftJoinModel model;
        model.setLeftModel(&sorted);
        model.setRightModel(&rightModel);
        model.setJoinRole("id");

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
        TreeModel leftModel({ "A", "B" });
        TestModel rightModel({{ "name", { "A", "B" }}, { "title", { "t1", "t2" }}});

        LeftJoinModel model;
        QAbstractItemModelTester tester(&model);
        model.setLeftModel(&leftModel);
        model.setRightModel(&rightModel);
        model.setJoinRole("name");
        QCOMPARE(model.rowCount(), 2);

        ModelSignalsSpy signalsSpy(&model);

        const auto parent = leftModel.index(0, 0);

        for (int i = 0; i < 4; i++)
            leftModel.insert(QString::number(i), i, parent);

        leftModel.rename("x", leftModel.index(1, 0, parent));
        leftModel.rename("y", leftModel.index(3, 0, parent));
        leftModel.remove(0, parent);

        QCOMPARE(signalsSpy.count(), 0);

        // changes of the top level are still handled
        leftModel.rename("B", leftModel.index(0, 0));
        QCOMPARE(signalsSpy.count(), 1);
        QCOMPARE(model.index(0, 0).data(model.roleNames().key("title")), "t2");
    }
};

QTEST_MAIN(TestLeftJoinModel)
#include "tst_LeftJoinModel.moc"
