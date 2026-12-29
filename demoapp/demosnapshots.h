#pragma once

#include "qtmodelstoolkit/snapshotmodel.h"
#include "qtmodelstoolkit/snapshotobject.h"

// SnapshotModel and SnapshotObject take snapshots only from C++. Those types
// make it possible also from QML. They are registered in main.cpp, in the module
// QtModelsToolkitDemo.Snapshots.

class DemoSnapshotModel : public qtmt::SnapshotModel
{
    Q_OBJECT

public:
    explicit DemoSnapshotModel(QObject* parent = nullptr);

    Q_INVOKABLE void grab(QAbstractItemModel* model, bool recursive = true);
};

class DemoSnapshotObject : public qtmt::SnapshotObject
{
    Q_OBJECT

public:
    explicit DemoSnapshotObject(QObject* parent = nullptr);

    Q_INVOKABLE void grab(QObject* object);
};
