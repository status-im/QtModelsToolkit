#include <QTest>
#include <QSignalSpy>

#include <qtmodelstoolkit/singleroleaggregator.h>
#include <qtmodelstoolkit/testing/testmodel.h>

using namespace qtmt;

namespace {

class ChildSingleRoleAggregator : public SingleRoleAggregator {
    Q_OBJECT

public:
    explicit ChildSingleRoleAggregator(QObject */*parent*/ = nullptr) {}

    int calculationsCount = 0;

protected slots:
    QVariant calculateAggregation() override
    {
        calculationsCount++;
        return {};
    }
};

} // anonymous namespace

class TestSingleRoleAggregator : public QObject
{
    Q_OBJECT

private:
    QString m_roleNameWarningText = "Provided role name does not exist in the current model";

private slots:

    void testRoleName() {
        ChildSingleRoleAggregator aggregator;
        TestModel sourceModel({
            { "chainId", { "12", "13", "1", "321" }},
            { "balance", { "0.123", "0.0000015", "1.45", "25.45221001" }}
        });
        QSignalSpy roleNameSpy(&aggregator, &SingleRoleAggregator::roleNameChanged);

        // Test 1 - Assign role name but model is nullptr
        aggregator.setRoleName("TestRole");
        QCOMPARE(aggregator.roleName(), QString("TestRole"));
        QCOMPARE(roleNameSpy.count(), 1);

        // Test 2 - New role but doesn't exist in the current model
        aggregator.setModel(&sourceModel);
        aggregator.setRoleName("TestRole2");
        QCOMPARE(aggregator.roleName(), QString("TestRole2"));
        QCOMPARE(roleNameSpy.count(), 2);

        // Test 3 - New role existing in the current model
        aggregator.setRoleName("balance");
        QCOMPARE(aggregator.roleName(), QString("balance"));
        QCOMPARE(roleNameSpy.count(), 3);
    }

    void testDataChangedRoles_data() {
        QTest::addColumn<QVector<int>>("roles");
        QTest::addColumn<bool>("recalculated");

        QTest::newRow("aggregated role") << QVector<int>{ 1 } << true;
        QTest::newRow("other role") << QVector<int>{ 0 } << false;
        QTest::newRow("both roles") << QVector<int>{ 0, 1 } << true;

        // empty list means that all roles may be changed
        QTest::newRow("empty roles") << QVector<int>{} << true;
    }

    void testDataChangedRoles() {
        QFETCH(QVector<int>, roles);
        QFETCH(bool, recalculated);

        ChildSingleRoleAggregator aggregator;
        TestModel sourceModel({
            { "chainId", { "12", "13" }},
            { "balance", { "1", "2" }}
        });

        aggregator.setRoleName("balance");
        aggregator.setModel(&sourceModel);
        aggregator.calculationsCount = 0;

        emit sourceModel.dataChanged(sourceModel.index(0, 0),
                                     sourceModel.index(1, 0), roles);

        QCOMPARE(aggregator.calculationsCount, recalculated ? 1 : 0);
    }
};

QTEST_MAIN(TestSingleRoleAggregator)
#include "tst_SingleRoleAggregator.moc"
