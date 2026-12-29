#include "demosnapshots.h"

DemoSnapshotModel::DemoSnapshotModel(QObject* parent)
    : qtmt::SnapshotModel(parent)
{
}

void DemoSnapshotModel::grab(QAbstractItemModel* model, bool recursive)
{
    if (model)
        grabSnapshot(*model, recursive);
}

DemoSnapshotObject::DemoSnapshotObject(QObject* parent)
    : qtmt::SnapshotObject(parent)
{
}

void DemoSnapshotObject::grab(QObject* object)
{
    grabSnapshot(object);
}
