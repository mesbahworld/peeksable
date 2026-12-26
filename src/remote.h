#pragma once

#include <QObject>
#include <qqmlregistration.h>

/**
 * Lets a second `peeksable` command control the one that is already running, over D-Bus.
 * This is what keyboard shortcuts use.
 */
class Remote : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.mesbahworld.peeksable")
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit Remote(QObject *parent = nullptr);

    /// Sends the command to a running instance. Returns false if there is none.
    static bool send(const QString &command);

public Q_SLOTS:
    Q_SCRIPTABLE void choose();
    Q_SCRIPTABLE void toggle();
    Q_SCRIPTABLE void quit();

Q_SIGNALS:
    void chooseRequested();
    void toggleRequested();
};
