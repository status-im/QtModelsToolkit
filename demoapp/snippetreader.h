#pragma once

#include <QObject>
#include <QUrl>
#include <qqmlregistration.h>

// Provides parts of the example's source code to be displayed in the app.
class SnippetReader : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    // Returns the code placed between pairs of "//! [snippet]" lines, with
    // common indentation removed. Only files from Qt resources are supported.
    Q_INVOKABLE QString read(const QUrl& url) const;
};
