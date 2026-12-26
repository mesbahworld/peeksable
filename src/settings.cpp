#include "settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

Settings::Settings(QObject *parent)
    : Settings(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation), parent)
{
}

Settings::Settings(const QString &configDir, QObject *parent)
    : QObject(parent)
    , m_autostartFile(configDir + "/autostart/io.github.mesbahworld.peeksable.desktop"_L1)
    , m_settings(configDir + "/peeksable/settings.ini"_L1, QSettings::IniFormat)
{
}

qreal Settings::iconOpacity() const
{
    return std::clamp(m_settings.value("MinimizedIcons/Opacity"_L1, 1.0).toDouble(), MinimumOpacity, 1.0);
}

void Settings::setIconOpacity(qreal opacity)
{
    if (!qFuzzyCompare(opacity, iconOpacity())) {
        m_settings.setValue("MinimizedIcons/Opacity"_L1, std::clamp(opacity, MinimumOpacity, 1.0));
        Q_EMIT iconOpacityChanged();
    }
}

bool Settings::iconGlow() const
{
    return m_settings.value("MinimizedIcons/Glow"_L1, true).toBool();
}

void Settings::setIconGlow(bool glow)
{
    if (glow != iconGlow()) {
        m_settings.setValue("MinimizedIcons/Glow"_L1, glow);
        Q_EMIT iconGlowChanged();
    }
}

bool Settings::autostart() const
{
    QFile file(m_autostartFile);
    // "Hidden" is how other programs switch an entry off without deleting it.
    return file.open(QIODevice::ReadOnly) && !file.readAll().contains("\nHidden=true");
}

void Settings::setAutostart(bool autostart)
{
    if (autostart == this->autostart()) {
        return;
    }
    if (autostart) {
        QDir().mkpath(QFileInfo(m_autostartFile).path());
        QSaveFile file(m_autostartFile);
        const QString entry = uR"([Desktop Entry]
Type=Application
Name=Peeksable
Comment=Watch running windows in small floating previews
Exec="%1" --background
Icon=io.github.mesbahworld.peeksable
X-KDE-autostart-after=panel
)"_s.arg(QCoreApplication::applicationFilePath());
        if (!file.open(QIODevice::WriteOnly) || file.write(entry.toUtf8()) < 0 || !file.commit()) {
            qWarning("Cannot save %s: %s", qPrintable(m_autostartFile), qPrintable(file.errorString()));
        }
    } else {
        QFile::remove(m_autostartFile);
    }
    Q_EMIT autostartChanged();
}
