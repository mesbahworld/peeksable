#pragma once

#include "arranger.h"

#include <QObject>
#include <qqmlregistration.h>

/**
 * Commands that come from outside the window: the tray icon, the keyboard shortcut, and, over
 * D-Bus, a second `peeksable` process.
 */
class Remote : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "io.github.mesbahworld.peeksable")
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit Remote(QObject *parent = nullptr);

    static bool isRunning();
    /// Sends a command to a running instance. Returns false if there is none.
    static bool send(const QString &command, const QVariantList &arguments = {});

public Q_SLOTS:
    /// Opens the main window. The activation token is what allows it to come to the front.
    Q_SCRIPTABLE void open(const QString &activationToken = {});
    Q_SCRIPTABLE void toggle();
    /// Layout names are those of Arranger::Layout, in lower case. Unknown names are ignored.
    Q_SCRIPTABLE void organize(const QString &layout);
    Q_SCRIPTABLE void quit();

Q_SIGNALS:
    void openRequested();
    void toggleRequested();
    void organizeRequested(Arranger::Layout layout);
};
