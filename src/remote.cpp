#include "remote.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>

using namespace Qt::StringLiterals;

namespace
{
const QString s_service = u"io.github.mesbahworld.peeksable"_s;
const QString s_path = u"/Peeksable"_s;
}

Remote::Remote(QObject *parent)
    : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.registerObject(s_path, this, QDBusConnection::ExportScriptableSlots);
    if (!bus.registerService(s_service)) {
        qWarning("Cannot register %s on D-Bus; keyboard shortcuts will not work", qPrintable(s_service));
    }
}

bool Remote::send(const QString &command)
{
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.interface() || !bus.interface()->isServiceRegistered(s_service)) {
        return false;
    }
    const QDBusMessage reply = bus.call(QDBusMessage::createMethodCall(s_service, s_path, s_service, command));
    if (reply.type() == QDBusMessage::ErrorMessage) {
        qWarning("%s", qPrintable(reply.errorMessage()));
    }
    return true;
}

void Remote::choose()
{
    Q_EMIT chooseRequested();
}

void Remote::toggle()
{
    Q_EMIT toggleRequested();
}

void Remote::quit()
{
    QCoreApplication::quit();
}
