#include <QSignalSpy>
#include <QTest>

#include <memory>
#include <utility>

#include <qtmodelstoolkit/rolesrenamingmodel.h>
#include <qtmodelstoolkit/testing/testmodel.h>

using namespace qtmt;

namespace {

// Collects messages printed within the scope, replaces QTest::failOnWarning
// which is not available in Qt 5
class MessagesCollector {
public:
    MessagesCollector() {
        s_messages.clear();
        m_previousHandler = qInstallMessageHandler(
                    [](QtMsgType, const QMessageLogContext&, const QString& message) {
            s_messages << message;
        });
    }

    ~MessagesCollector() {
        qInstallMessageHandler(m_previousHandler);
    }

    QStringList take() {
        return std::exchange(s_messages, {});
    }

private:
    static inline QStringList s_messages;
    QtMessageHandler m_previousHandler;
};

} // unnamed namespace

class TestRolesRenamingModel: public QObject
{
    Q_OBJECT

private slots:
    void initializationWithBrokenMappingTest()
    {
        TestModel sourceModel({"id", "name", "color"});
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename;
        rename.setFrom("someIdFrom");
        rename.setTo("someIdTo");

        mapping.append(&mapping, &rename);

        model.setSourceModel(&sourceModel);

        QTest::ignoreMessage(QtWarningMsg,
                             "RolesRenamingModel: specified source roles not "
                             "found: \"someIdFrom\"!");

        QHash<int, QByteArray> expectedRoles = {
            {0, "id"}, {1, "name"}, {2, "color"}
        };
        QCOMPARE(model.roleNames(), expectedRoles);
    }

    void remappingTest()
    {
        TestModel sourceModel({"id", "name", "color"});
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename_1;
        rename_1.setFrom("id");
        rename_1.setTo("tokenId");
        mapping.append(&mapping, &rename_1);

        RoleRename rename_2;
        rename_2.setFrom("name");
        rename_2.setTo("tokenName");
        mapping.append(&mapping, &rename_2);

        model.setSourceModel(&sourceModel);

        QHash<int, QByteArray> expectedRoles = {
            {0, "tokenId"}, {1, "tokenName"}, {2, "color"}
        };
        QCOMPARE(model.roleNames(), expectedRoles);
    }

    void addMappingAfterFetchingRoleNamesTest()
    {
        TestModel sourceModel({"id", "name", "color"});
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename_1;
        rename_1.setFrom("id");
        rename_1.setTo("tokenId");
        mapping.append(&mapping, &rename_1);

        model.setSourceModel(&sourceModel);

        QHash<int, QByteArray> expectedRoles = {
            {0, "tokenId"}, {1, "name"}, {2, "color"}
        };
        QCOMPARE(model.roleNames(), expectedRoles);

        RoleRename rename_2;
        rename_2.setFrom("name");
        rename_2.setTo("tokenName");

        QTest::ignoreMessage(QtWarningMsg,
                             "RolesRenamingModel: role names mapping cannot be "
                             "modified after fetching role names!");
        mapping.append(&mapping, &rename_2);

        QCOMPARE(model.roleNames(), expectedRoles);
    }

    void duplicatedNamesTest()
    {
        TestModel sourceModel({"id", "name", "color"});
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename_1;
        rename_1.setFrom("id");
        rename_1.setTo("name");
        mapping.append(&mapping, &rename_1);

        model.setSourceModel(&sourceModel);

        QTest::ignoreMessage(QtWarningMsg,
                             "RolesRenamingModel: model cannot contain "
                             "duplicated role names!");

        QCOMPARE(model.roleNames(), {});
    }

    void incompleteMappingTest()
    {
        TestModel sourceModel({"id", "name", "color"});
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename_1, rename_2, rename_3;
        rename_1.setFrom("id");
        rename_2.setTo("tokenName");
        rename_3.setFrom("color");
        rename_3.setTo("tokenColor");
        mapping.append(&mapping, &rename_1);
        mapping.append(&mapping, &rename_2);
        mapping.append(&mapping, &rename_3);

        MessagesCollector messages;
        model.setSourceModel(&sourceModel);

        // original names are used
        QHash<int, QByteArray> expectedRoles1 = {
            {0, "id"}, {1, "name"}, {2, "tokenColor"}
        };
        QCOMPARE(model.roleNames(), expectedRoles1);
        QCOMPARE(messages.take(), (QStringList{
                     "RolesRenamingModel: mapping from \"id\" to \"\" is ignored, "
                     "both names must be set before fetching role names!",
                     "RolesRenamingModel: mapping from \"\" to \"tokenName\" is "
                     "ignored, both names must be set before fetching role "
                     "names!"
                 }));

        // new names are provided on the next fetch
        rename_1.setTo("tokenId");
        rename_2.setFrom("name");

        QHash<int, QByteArray> expectedRoles2 = {
            {0, "tokenId"}, {1, "tokenName"}, {2, "tokenColor"}
        };
        QCOMPARE(model.roleNames(), expectedRoles2);
        QCOMPARE(messages.take(), QStringList{});
    }

    void roleMappedMultipleTimesTest()
    {
        TestModel sourceModel({"id", "name", "color"});
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename_1, rename_2;
        rename_1.setFrom("id");
        rename_1.setTo("tokenId");
        rename_2.setFrom("id");
        rename_2.setTo("key");
        mapping.append(&mapping, &rename_1);
        mapping.append(&mapping, &rename_2);

        MessagesCollector messages;
        model.setSourceModel(&sourceModel);

        QHash<int, QByteArray> expectedRoles = {
            {0, "key"}, {1, "name"}, {2, "color"}
        };
        QCOMPARE(model.roleNames(), expectedRoles);
        QCOMPARE(messages.take(), QStringList{
                     "RolesRenamingModel: role \"id\" is mapped multiple times, "
                     "the last mapping is used!" });
    }

    void nullInMappingTest()
    {
        TestModel sourceModel({"id", "name", "color"});
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename;
        rename.setFrom("id");
        rename.setTo("tokenId");
        mapping.append(&mapping, nullptr);
        mapping.append(&mapping, &rename);

        model.setSourceModel(&sourceModel);

        QHash<int, QByteArray> expectedRoles = {
            {0, "tokenId"}, {1, "name"}, {2, "color"}
        };
        QCOMPARE(model.roleNames(), expectedRoles);
    }

    void roleRenameDeletedTest()
    {
        TestModel sourceModel1({"id", "name", "color"});
        TestModel sourceModel2({"name", "id", "color"});
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        auto rename_1 = std::make_unique<RoleRename>();
        rename_1->setFrom("id");
        rename_1->setTo("tokenId");
        mapping.append(&mapping, rename_1.get());

        auto rename_2 = std::make_unique<RoleRename>();
        rename_2->setFrom("name");
        rename_2->setTo("tokenName");
        mapping.append(&mapping, rename_2.get());

        model.setSourceModel(&sourceModel1);

        // deleted before fetching role names
        rename_1.reset();

        QHash<int, QByteArray> expectedRoles1 = {
            {0, "id"}, {1, "tokenName"}, {2, "color"}
        };
        QCOMPARE(model.roleNames(), expectedRoles1);

        // deleted after fetching role names
        rename_2.reset();
        QCOMPARE(model.roleNames(), expectedRoles1);

        model.setSourceModel(&sourceModel2);

        QHash<int, QByteArray> expectedRoles2 = {
            {0, "name"}, {1, "id"}, {2, "color"}
        };
        QCOMPARE(model.roleNames(), expectedRoles2);
    }

    // Role names are fetched multiple times by consumers, the warning should be
    // printed only once for a given set of source's roles.
    void warningsAreNotRepeatedTest()
    {
        TestModel sourceModel1(QList<QString>{"id", "name"});
        TestModel sourceModel2(QList<QString>{"id", "color"});
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename;
        rename.setFrom("other");
        rename.setTo("renamed");
        mapping.append(&mapping, &rename);

        const QStringList warning = {
            "RolesRenamingModel: specified source roles not found: \"other\"!"
        };
        QHash<int, QByteArray> expectedRoles1 = {{0, "id"}, {1, "name"}};
        QHash<int, QByteArray> expectedRoles2 = {{0, "id"}, {1, "color"}};

        MessagesCollector messages;
        model.setSourceModel(&sourceModel1);

        QCOMPARE(model.roleNames(), expectedRoles1);
        QCOMPARE(model.roleNames(), expectedRoles1);
        QCOMPARE(messages.take(), warning);

        model.setSourceModel(&sourceModel2);

        QCOMPARE(model.roleNames(), expectedRoles2);
        QCOMPARE(model.roleNames(), expectedRoles2);
        QCOMPARE(messages.take(), warning);
    }

    void duplicatedNamesWarningIsNotRepeatedTest()
    {
        TestModel sourceModel({"id", "name", "color"});
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename_1;
        rename_1.setFrom("id");
        rename_1.setTo("name");
        mapping.append(&mapping, &rename_1);

        MessagesCollector messages;
        model.setSourceModel(&sourceModel);

        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.roleNames(), {});
        QCOMPARE(messages.take(), QStringList{
                     "RolesRenamingModel: model cannot contain duplicated role "
                     "names!" });

        // the mapping may be still completed
        RoleRename rename_2;
        rename_2.setFrom("name");
        rename_2.setTo("id");
        mapping.append(&mapping, &rename_2);

        QHash<int, QByteArray> expectedRoles = {
            {0, "name"}, {1, "id"}, {2, "color"}
        };
        QCOMPARE(model.roleNames(), expectedRoles);
        QCOMPARE(messages.take(), QStringList{});
    }

    // In ListModel roles are defined on the first insertion, without a reset
    void sourceRolesInitializedOnInsertionTest()
    {
        TestModel sourceModel;
        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename;
        rename.setFrom("id");
        rename.setTo("tokenId");
        mapping.append(&mapping, &rename);

        model.setSourceModel(&sourceModel);
        QCOMPARE(model.roleNames(), {});

        sourceModel.appendAndInitRoles({{ "name", { "a" }}, { "id", { 1 }}});

        QHash<int, QByteArray> expectedRoles1 = {{0, "name"}, {1, "tokenId"}};
        QCOMPARE(model.roleNames(), expectedRoles1);

        sourceModel.reset({{ "id", { 1 }}, { "color", { "red" }}});

        QHash<int, QByteArray> expectedRoles2 = {{0, "tokenId"}, {1, "color"}};
        QCOMPARE(model.roleNames(), expectedRoles2);

        model.setSourceModel(nullptr);
        QCOMPARE(model.roleNames(), {});
    }

    void resettingFromToPropertiesTest()
    {
        RoleRename rename;

        rename.setFrom("id");
        QCOMPARE(rename.from(), "id");
        QCOMPARE(rename.to(), "");

        QTest::ignoreMessage(QtWarningMsg,
                             "RoleRename: property \"from\" is intended to be "
                             "initialized once and not changed!");
        rename.setFrom("id2");
        QCOMPARE(rename.from(), "id");
        QCOMPARE(rename.to(), "");

        rename.setTo("myId");
        QCOMPARE(rename.from(), "id");
        QCOMPARE(rename.to(), "myId");

        QTest::ignoreMessage(QtWarningMsg,
                             "RoleRename: property \"to\" is intended to be "
                             "initialized once and not changed!");
        rename.setTo("myId2");
        QCOMPARE(rename.from(), "id");
        QCOMPARE(rename.to(), "myId");
    }

    void sourceModelDeletedTest()
    {
        auto sourceModel = std::make_unique<TestModel>(
            QList<QPair<QString, QVariantList>> {
               { "id", { 1, 2, 3 }},
               { "name", { "a", "b", "c" }},
               { "color", { "red", "green", "blue" }}
            });

        RolesRenamingModel model;

        QQmlListProperty<RoleRename> mapping = model.mapping();

        RoleRename rename_1;
        rename_1.setFrom("id");
        rename_1.setTo("tokenId");
        mapping.append(&mapping, &rename_1);

        RoleRename rename_2;
        rename_2.setFrom("name");
        rename_2.setTo("tokenName");
        mapping.append(&mapping, &rename_2);

        model.setSourceModel(sourceModel.get());

        QHash<int, QByteArray> expectedRoles = {
            {0, "tokenId"}, {1, "tokenName"}, {2, "color"}
        };
        QCOMPARE(model.roleNames(), expectedRoles);
        QCOMPARE(model.rowCount(), 3);

        QCOMPARE(model.data(model.index(0, 0), 0), 1);
        QCOMPARE(model.data(model.index(0, 0), 1), "a");
        QCOMPARE(model.data(model.index(2, 0), 0), 3);
        QCOMPARE(model.data(model.index(2, 0), 1), "c");

        QSignalSpy destroyedSpy(sourceModel.get(), &QObject::destroyed);
        sourceModel.reset();

        QCOMPARE(destroyedSpy.size(), 1);

        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.rowCount(), 0);

        QCOMPARE(model.roleNames(), {});
        QCOMPARE(model.data(model.index(0, 0), 0), {});
        QCOMPARE(model.data(model.index(0, 0), 1), {});
        QCOMPARE(model.data(model.index(2, 0), 0), {});
        QCOMPARE(model.data(model.index(2, 0), 1), {});
    }
};

QTEST_MAIN(TestRolesRenamingModel)
#include "tst_RolesRenamingModel.moc"
