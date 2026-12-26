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

    const QSize screen{1920, 1080};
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
            QVERIFY(QRect({}, screen).contains(rect));
            for (int b = a + 1; b < 3; ++b) {
                QVERIFY(!rect.intersects(get(store, b, PreviewStore::GeometryRole).toRect()));
            }
        }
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
