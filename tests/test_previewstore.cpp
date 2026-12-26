#include "previewstore.h"

#include <QSignalSpy>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

/// Stands in for TaskManager::TasksModel: same role names.
class FakeWindows : public QStandardItemModel
{
public:
    enum { WinIdList = Qt::UserRole + 1, AppId, AppName, Geometry, IsMapped };
    QHash<int, QByteArray> roleNames() const override
    {
        return {{WinIdList, "WinIdList"}, {AppId, "AppId"}, {AppName, "AppName"}, {Geometry, "Geometry"}, {IsMapped, "IsMapped"}};
    }
    void open(const QString &id, const QString &app, const QString &title, bool mapped = true)
    {
        auto item = new QStandardItem(title);
        item->setData(QVariantList{id}, WinIdList);
        item->setData(app, AppId);
        item->setData(app.toUpper(), AppName);
        item->setData(QRect(0, 0, 1600, 900), Geometry);
        item->setData(mapped, IsMapped);
        appendRow(item);
    }
    void close(const QString &id)
    {
        for (int row = 0; row < rowCount(); ++row) {
            if (item(row)->data(WinIdList).toList().constFirst() == id) {
                removeRow(row);
                return;
            }
        }
    }
};

class TestPreviewStore : public QObject
{
    Q_OBJECT

    const QRect screen{0, 0, 1920, 1018}; // without the panel
    QTemporaryDir dir;
    QString path;

    static QVariant get(const PreviewStore &store, int row, int role) { return store.data(store.index(row), role); }

private Q_SLOTS:
    void init()
    {
        path = dir.filePath(QString::fromLatin1(QTest::currentTestFunction()) + u"/previews.json"_s);
    }

    void remembersEverything()
    {
        FakeWindows windows;
        windows.open(u"w1"_s, u"chrome"_s, u"Docs"_s);
        {
            PreviewStore store(path, nullptr);
            store.setWindows(&windows);
            store.addWindow(u"w1"_s, u"eDP-1"_s, screen);
            const QString id = get(store, 0, PreviewStore::PreviewIdRole).toString();
            store.setGeometry(id, u"HDMI-1"_s, {10, 20, 300, 200});
            store.setMinimized(id, true);
            store.setHidden(true);
        }
        PreviewStore store(path, nullptr);
        QCOMPARE(store.count(), 1);
        QVERIFY(store.hidden());
        QCOMPARE(get(store, 0, PreviewStore::GeometryRole).toRect(), QRect(10, 20, 300, 200));
        QCOMPARE(get(store, 0, PreviewStore::ScreenNameRole).toString(), u"HDMI-1"_s);
        QVERIFY(get(store, 0, PreviewStore::MinimizedRole).toBool());
        QCOMPARE(get(store, 0, PreviewStore::WindowIdRole).toString(), QString());
        QCOMPARE(QFile::permissions(path) & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
    }

    void restartPicksTheBestTitle()
    {
        FakeWindows windows;
        windows.open(u"a"_s, u"code"_s, u"main.cpp - alpha - Code"_s);
        windows.open(u"b"_s, u"code"_s, u"main.cpp - beta - Code"_s);
        {
            PreviewStore store(path, nullptr);
            store.setWindows(&windows);
            store.addWindow(u"b"_s, u"eDP-1"_s, screen);
        }
        FakeWindows later;
        later.open(u"x"_s, u"chrome"_s, u"beta"_s);
        later.open(u"y"_s, u"code"_s, u"readme.md - alpha - Code"_s);
        later.open(u"z"_s, u"code"_s, u"readme.md - beta - Code"_s);
        PreviewStore store(path, nullptr);
        store.setWindows(&later);
        store.rematch();
        QCOMPARE(store.boundWindows(), QStringList{u"z"_s});
    }

    void closedWindowWaitsForANewOne()
    {
        FakeWindows windows;
        windows.open(u"test"_s, u"chrome"_s, u"Playwright"_s);
        windows.open(u"private"_s, u"chrome"_s, u"Mail"_s);
        PreviewStore store(path, nullptr);
        store.setWindows(&windows);
        store.addWindow(u"test"_s, u"eDP-1"_s, screen);
        store.rematch();

        windows.close(u"test"_s);
        store.rematch();
        QCOMPARE(store.boundWindows(), QStringList()); // not the other Chrome window
        store.rematch();
        QCOMPARE(store.boundWindows(), QStringList());

        windows.open(u"test2"_s, u"chrome"_s, u"about:blank"_s);
        store.rematch();
        QCOMPARE(store.boundWindows(), QStringList{u"test2"_s});
        QCOMPARE(store.count(), 1);
    }

    void windowIsUsedOnlyOnceMapped()
    {
        FakeWindows windows;
        windows.open(u"w"_s, u"chrome"_s, u"Docs"_s);
        {
            PreviewStore store(path, nullptr);
            store.setWindows(&windows);
            store.addWindow(u"w"_s, u"eDP-1"_s, screen);
        }
        FakeWindows later;
        later.open(u"x"_s, u"chrome"_s, u"Docs"_s, false);
        PreviewStore store(path, nullptr);
        store.setWindows(&later);
        store.rematch();
        QCOMPARE(store.boundWindows(), QStringList());
        later.item(0)->setData(true, FakeWindows::IsMapped);
        QTRY_COMPARE(store.boundWindows(), QStringList{u"x"_s});
    }

    void replacementOpenedAtOnceIsNew()
    {
        FakeWindows windows;
        windows.open(u"one"_s, u"chrome"_s, u"Run 1"_s);
        PreviewStore store(path, nullptr);
        store.setWindows(&windows);
        store.addWindow(u"one"_s, u"eDP-1"_s, screen);
        store.rematch();
        windows.close(u"one"_s);
        windows.open(u"two"_s, u"chrome"_s, u"Run 2"_s);
        store.rematch();
        QCOMPARE(store.boundWindows(), QStringList{u"two"_s});
    }

    void waitingPreviewIsReusedWithItsPlace()
    {
        FakeWindows windows;
        windows.open(u"one"_s, u"chrome"_s, u"Run 1"_s);
        windows.open(u"other"_s, u"chrome"_s, u"Mail"_s);
        PreviewStore store(path, nullptr);
        store.setWindows(&windows);
        store.addWindow(u"one"_s, u"eDP-1"_s, screen);
        store.rematch();
        store.setGeometry(get(store, 0, PreviewStore::PreviewIdRole).toString(), u"eDP-1"_s, {5, 6, 320, 180});
        windows.close(u"one"_s);
        store.rematch();
        store.addWindow(u"other"_s, u"eDP-1"_s, screen);
        QCOMPARE(store.count(), 1);
        QCOMPARE(get(store, 0, PreviewStore::GeometryRole).toRect(), QRect(5, 6, 320, 180));
    }

    void severalPreviewsDoNotOverlap()
    {
        FakeWindows windows;
        PreviewStore store(path, nullptr);
        store.setWindows(&windows);
        for (const QString &id : {u"1"_s, u"2"_s, u"3"_s}) {
            windows.open(id, u"app"_s + id, id);
            store.addWindow(id, u"eDP-1"_s, screen);
        }
        QCOMPARE(store.count(), 3);
        for (int a = 0; a < 3; ++a) {
            const QRect rect = get(store, a, PreviewStore::GeometryRole).toRect();
            QVERIFY(screen.contains(rect));
            for (int b = a + 1; b < 3; ++b) {
                QVERIFY(!rect.intersects(get(store, b, PreviewStore::GeometryRole).toRect()));
            }
        }
    }

    void iconsHaveTheirOwnPosition()
    {
        FakeWindows windows;
        windows.open(u"w"_s, u"chrome"_s, u"Docs"_s);
        const QRect place(700, 500, 320, 180);
        {
            PreviewStore store(path, nullptr);
            store.setWindows(&windows);
            store.addWindow(u"w"_s, u"eDP-1"_s, screen);
            const QString id = get(store, 0, PreviewStore::PreviewIdRole).toString();
            store.setGeometry(id, u"eDP-1"_s, place);
            QCOMPARE(get(store, 0, PreviewStore::IconPositionRole).toPoint(), place.topLeft());
            store.setIconPosition(id, u"eDP-1"_s, {10, 0});
        }
        PreviewStore store(path, nullptr);
        QCOMPARE(get(store, 0, PreviewStore::IconPositionRole).toPoint(), QPoint(10, 0));
        QCOMPARE(get(store, 0, PreviewStore::GeometryRole).toRect(), place); // restoring goes back to it
    }

    void orderIsKept()
    {
        FakeWindows windows;
        const auto titles = [](const PreviewStore &store) {
            QStringList list;
            for (int row = 0; row < store.count(); ++row) {
                list << get(store, row, PreviewStore::SourceTitleRole).toString();
            }
            return list;
        };
        {
            PreviewStore store(path, nullptr);
            store.setWindows(&windows);
            for (const QString &id : {u"a"_s, u"b"_s, u"c"_s}) {
                windows.open(id, u"app"_s, id);
                store.addWindow(id, u"eDP-1"_s, screen);
            }
            QCOMPARE(titles(store), (QStringList{u"c"_s, u"b"_s, u"a"_s})); // a new one is in front
            store.move(0, 2);
            QCOMPARE(titles(store), (QStringList{u"b"_s, u"a"_s, u"c"_s}));
            store.move(2, 0);
            store.move(1, 2);
            QCOMPARE(titles(store), (QStringList{u"c"_s, u"a"_s, u"b"_s}));
            store.move(0, 3); // out of range
            QCOMPARE(titles(store), (QStringList{u"c"_s, u"a"_s, u"b"_s}));
        }
        QCOMPARE(titles(PreviewStore(path, nullptr)), (QStringList{u"c"_s, u"a"_s, u"b"_s}));
    }

    void arrangingKeepsIconsApart()
    {
        FakeWindows windows;
        PreviewStore store(path, nullptr);
        store.setWindows(&windows);
        for (const QString &id : {u"a"_s, u"b"_s, u"c"_s, u"d"_s}) {
            windows.open(id, u"app"_s + id, id);
            store.addWindow(id, u"eDP-1"_s, screen);
        }
        store.setMinimized(get(store, 0, PreviewStore::PreviewIdRole).toString(), true);
        store.setMinimized(get(store, 2, PreviewStore::PreviewIdRole).toString(), true);
        using Arranger::Layout;
        for (const Layout layout : {Layout::Left, Layout::Right, Layout::Top, Layout::Bottom, Layout::Grid, Layout::Stack}) {
            store.arrange(layout, u"eDP-1"_s, screen);
            QList<QRect> rects;
            for (int row = 0; row < 4; ++row) {
                const bool icon = get(store, row, PreviewStore::MinimizedRole).toBool();
                rects << (icon ? QRect(get(store, row, PreviewStore::IconPositionRole).toPoint(), QSize(PreviewStore::IconSize, PreviewStore::IconSize))
                               : get(store, row, PreviewStore::GeometryRole).toRect());
                QVERIFY(screen.contains(rects.last()));
            }
            QVERIFY(!rects[0].intersects(rects[2]));
            for (const int icon : {0, 2}) {
                QVERIFY(!rects[icon].intersects(rects[1]));
                QVERIFY(!rects[icon].intersects(rects[3]));
            }
            QCOMPARE(rects[1].intersects(rects[3]), layout == Layout::Stack);
        }
        const QRect before = get(store, 1, PreviewStore::GeometryRole).toRect();
        store.arrange(Layout::Left, u"another screen"_s, screen);
        QCOMPARE(get(store, 1, PreviewStore::GeometryRole).toRect(), before);
    }

    void titleUpdatesAreFollowed()
    {
        FakeWindows windows;
        windows.open(u"w"_s, u"chrome"_s, u"First"_s);
        PreviewStore store(path, nullptr);
        store.setWindows(&windows);
        store.addWindow(u"w"_s, u"eDP-1"_s, screen);
        QSignalSpy spy(&store, &QAbstractItemModel::dataChanged);
        windows.item(0)->setText(u"Second"_s);
        QVERIFY(spy.wait(2000));
        QCOMPARE(get(store, 0, PreviewStore::SourceTitleRole).toString(), u"Second"_s);
    }

    void brokenFileIsKept()
    {
        QDir().mkpath(QFileInfo(path).path());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{ not json");
        file.close();
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Ignoring .*"_s));
        PreviewStore store(path, nullptr);
        QCOMPARE(store.count(), 0);
        QVERIFY(QFile::exists(path + u".broken"_s));
    }
};

QTEST_MAIN(TestPreviewStore)
#include "test_previewstore.moc"
