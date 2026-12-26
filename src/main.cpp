#include "previewstore.h"
#include "remote.h"
#include "tray.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QQmlApplicationEngine>

#include <cstdio>

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    // Not QGuiApplication: the tray menu is a Qt widget.
    QApplication app(argc, argv);
    app.setApplicationName(u"peeksable"_s);
    app.setApplicationDisplayName(u"Peeksable"_s);
    app.setApplicationVersion(QStringLiteral(PEEKSABLE_VERSION));
    app.setDesktopFileName(u"io.github.mesbahworld.peeksable"_s);
    app.setWindowIcon(QIcon::fromTheme(u"io.github.mesbahworld.peeksable"_s, QIcon::fromTheme(u"view-preview"_s)));
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription(u"Floating live previews of running windows."_s);
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption toggle(u"toggle"_s, u"Hide or show all previews of the running instance."_s);
    const QCommandLineOption quit(u"quit"_s, u"Quit the running instance."_s);
    parser.addOptions({toggle, quit});
    parser.process(app);

    const QString command = parser.isSet(quit) ? u"quit"_s : parser.isSet(toggle) ? u"toggle"_s : u"choose"_s;
    if (Remote::send(command)) {
        return 0;
    }
    if (parser.isSet(quit)) {
        std::fputs("peeksable is not running.\n", stderr);
        return 1;
    }
    if (app.platformName() != "wayland"_L1) {
        std::fputs("peeksable needs a KDE Plasma Wayland session.\n", stderr);
        return 1;
    }

    QQmlApplicationEngine engine;
    engine.loadFromModule("Peeksable", "Main");
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    const Tray tray(engine.singletonInstance<PreviewStore *>("Peeksable", "Previews"),
                    engine.singletonInstance<Remote *>("Peeksable", "Remote"));
    return app.exec();
}
