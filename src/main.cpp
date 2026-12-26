#include "globalshortcut.h"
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
    parser.setApplicationDescription(u"Floating live previews of running windows.\n"
                                     "Without options: opens the main window, also of an instance that is already running."_s);
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption background(u"background"_s, u"Start without opening the main window."_s);
    const QCommandLineOption toggle(u"toggle"_s, u"Hide or show all previews."_s);
    const QCommandLineOption organize(u"organize"_s, u"Arrange the previews: left, right, top, bottom, grid or stack."_s, u"layout"_s);
    const QCommandLineOption quit(u"quit"_s, u"Quit the running instance."_s);
    parser.addOptions({background, toggle, organize, quit});
    parser.process(app);

    const bool sent = parser.isSet(quit) ? Remote::send(u"quit"_s)
        : parser.isSet(toggle)           ? Remote::send(u"toggle"_s)
        : parser.isSet(organize)         ? Remote::send(u"organize"_s, {parser.value(organize)})
        : parser.isSet(background)       ? Remote::isRunning()
                                         : Remote::send(u"open"_s, {qEnvironmentVariable("XDG_ACTIVATION_TOKEN")});
    if (sent) {
        return 0;
    }
    if (parser.isSet(quit) || parser.isSet(organize)) {
        std::fputs("peeksable is not running.\n", stderr);
        return 1;
    }
    if (app.platformName() != "wayland"_L1) {
        std::fputs("peeksable needs a KDE Plasma Wayland session.\n", stderr);
        return 1;
    }

    QQmlApplicationEngine engine;
    engine.setInitialProperties({{u"startInBackground"_s, parser.isSet(background) || parser.isSet(toggle)}});
    engine.loadFromModule("Peeksable", "Main");
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    const auto remote = engine.singletonInstance<Remote *>("Peeksable", "Remote");
    const Tray tray(engine.singletonInstance<PreviewStore *>("Peeksable", "Previews"), remote);
    QObject::connect(engine.singletonInstance<GlobalShortcut *>("Peeksable", "GlobalShortcut"), &GlobalShortcut::triggered, remote, &Remote::toggle);
    return app.exec();
}
