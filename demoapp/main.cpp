#include <QGuiApplication>
#include <QQmlApplicationEngine>

#include "demosnapshots.h"

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);

    qmlRegisterType<DemoSnapshotModel>("QtModelsToolkitDemo.Snapshots", 1, 0,
                                       "DemoSnapshotModel");
    qmlRegisterType<DemoSnapshotObject>("QtModelsToolkitDemo.Snapshots", 1, 0,
                                        "DemoSnapshotObject");

    QQmlApplicationEngine engine;

    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, [] { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    engine.loadFromModule("QtModelsToolkitDemo", "Main");

    return app.exec();
}
