#include "desktop.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

QRect Desktop::freeArea(const QString &screenName, const QRect &screenGeometry) const
{
    QDBusMessage call = QDBusMessage::createMethodCall(u"org.kde.plasmashell"_s, u"/StrutManager"_s,
                                                       u"org.kde.PlasmaShell.StrutManager"_s, u"availableScreenRect"_s);
    call << screenName;
    call.setAutoStartService(false);
    const QDBusReply<QRect> reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 300);
    const QRect free = reply.isValid() ? reply.value() & screenGeometry : QRect();
    return (free.isEmpty() ? screenGeometry : free).translated(-screenGeometry.topLeft());
}

void Desktop::raise(const QVariantList &rects)
{
    QJsonArray list;
    for (const QVariant &value : rects) {
        const QRect rect = value.toRectF().toRect();
        list.append(QJsonArray{rect.x(), rect.y(), rect.width(), rect.height()});
    }
    const QString script = uR"(
const surfaces = workspace.stackingOrder.filter(w => w.pid === %1 && w.skipTaskbar);
for (const [x, y, width, height] of %2) {
    const i = surfaces.findIndex(({frameGeometry: g}) => Math.abs(g.x - x) <= 1 && Math.abs(g.y - y) <= 1
                                                      && Math.abs(g.width - width) <= 1 && Math.abs(g.height - height) <= 1);
    if (i >= 0) {
        workspace.raiseWindow(surfaces.splice(i, 1)[0]);
    }
}
)"_s.arg(QString::number(QCoreApplication::applicationPid()), QString::fromUtf8(QJsonDocument(list).toJson(QJsonDocument::Compact)));

    // The runtime directory is private to the user.
    const QString path = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/peeksable-raise.js"_L1;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(script.toUtf8()) < 0) {
        qWarning("Cannot write %s: %s", qPrintable(path), qPrintable(file.errorString()));
        return;
    }
    file.close();

    const auto scripting = [](const QString &object, const QString &interface, const QString &method, const QVariantList &arguments) {
        QDBusMessage call = QDBusMessage::createMethodCall(u"org.kde.KWin"_s, object, interface, method);
        call.setArguments(arguments);
        call.setAutoStartService(false);
        return QDBusConnection::sessionBus().asyncCall(call);
    };
    static const QString name = u"peeksable-raise"_s;
    static const QString manager = u"org.kde.kwin.Scripting"_s;
    auto loading = new QDBusPendingCallWatcher(scripting(u"/Scripting"_s, manager, u"loadScript"_s, {path, name}), this);
    connect(loading, &QDBusPendingCallWatcher::finished, this, [=, this] {
        loading->deleteLater();
        const QDBusReply<int> id = *loading;
        if (!id.isValid() || id.value() < 0) {
            return; // the previous one is still running, or this is not KWin
        }
        const QString object = "/Scripting/Script"_L1 + QString::number(id.value());
        auto running = new QDBusPendingCallWatcher(scripting(object, u"org.kde.kwin.Script"_s, u"run"_s, {}), this);
        connect(running, &QDBusPendingCallWatcher::finished, this, [=] {
            running->deleteLater();
            scripting(u"/Scripting"_s, manager, u"unloadScript"_s, {name});
        });
    });
}
