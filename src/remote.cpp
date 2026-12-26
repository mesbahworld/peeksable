#include "remote.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QMetaEnum>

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

bool Remote::isRunning()
{
    const QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered(s_service);
}

bool Remote::send(const QString &command, const QVariantList &arguments)
{
    if (!isRunning()) {
        return false;
    }
    QDBusMessage call = QDBusMessage::createMethodCall(s_service, s_path, s_service, command);
    call.setArguments(arguments);
    const QDBusMessage reply = QDBusConnection::sessionBus().call(call);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        qWarning("%s", qPrintable(reply.errorMessage()));
    }
    return true;
}

void Remote::open(const QString &activationToken)
{
    if (!activationToken.isEmpty()) {
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toUtf8()); // Qt uses it for the next activation
    }
    Q_EMIT openRequested();
}

void Remote::toggle()
{
    Q_EMIT toggleRequested();
}

void Remote::organize(const QString &layout)
{
    const QMetaEnum layouts = QMetaEnum::fromType<Arranger::Layout>();
    for (int i = 0; i < layouts.keyCount(); ++i) {
        if (layout.compare(QLatin1StringView(layouts.key(i)), Qt::CaseInsensitive) == 0) {
            Q_EMIT organizeRequested(static_cast<Arranger::Layout>(layouts.value(i)));
        }
    }
}

void Remote::quit()
{
    QCoreApplication::quit();
}
