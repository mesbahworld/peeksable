#include "settings.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestSettings : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void remembersIconSettings()
    {
        QTemporaryDir dir;
        {
            Settings settings(dir.path(), nullptr);
            QCOMPARE(settings.iconOpacity(), 1.0);
            QVERIFY(settings.iconGlow());
            QSignalSpy spy(&settings, &Settings::iconOpacityChanged);
            settings.setIconOpacity(0.5);
            settings.setIconOpacity(0.5);
            QCOMPARE(spy.count(), 1);
            settings.setIconGlow(false);
        }
        Settings settings(dir.path(), nullptr);
        QCOMPARE(settings.iconOpacity(), 0.5);
        QVERIFY(!settings.iconGlow());
        settings.setIconOpacity(0); // an invisible icon could never be found again
        QCOMPARE(settings.iconOpacity(), Settings::MinimumOpacity);
    }

    void autostartIsADesktopFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"autostart/io.github.mesbahworld.peeksable.desktop"_s);
        Settings settings(dir.path(), nullptr);
        QVERIFY(!settings.autostart());
        settings.setAutostart(true);
        QVERIFY(settings.autostart());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadWrite));
        const QByteArray content = file.readAll();
        QVERIFY(content.startsWith("[Desktop Entry]\n"));
        QVERIFY(content.contains("Exec=\"" + QCoreApplication::applicationFilePath().toUtf8() + "\" --background\n"));
        file.write("Hidden=true\n");
        file.close();
        QVERIFY(!settings.autostart());
        settings.setAutostart(true);
        QVERIFY(settings.autostart());
        settings.setAutostart(false);
        QVERIFY(!settings.autostart());
        QVERIFY(!QFile::exists(path));
    }
};

QTEST_MAIN(TestSettings)
#include "test_settings.moc"
