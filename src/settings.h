#pragma once

#include <QObject>
#include <QSettings>
#include <qqmlregistration.h>

/// What the user can choose, apart from the previews themselves.
class Settings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    /// Opacity of minimized previews while the pointer is elsewhere.
    Q_PROPERTY(qreal iconOpacity READ iconOpacity WRITE setIconOpacity NOTIFY iconOpacityChanged)
    /// Whether minimized previews have a glow around them.
    Q_PROPERTY(bool iconGlow READ iconGlow WRITE setIconGlow NOTIFY iconGlowChanged)
    /// Whether Peeksable starts with the desktop session.
    Q_PROPERTY(bool autostart READ autostart WRITE setAutostart NOTIFY autostartChanged)

public:
    static constexpr qreal MinimumOpacity = 0.2;

    explicit Settings(QObject *parent = nullptr);
    /// @p configDir stands in for ~/.config.
    Settings(const QString &configDir, QObject *parent);

    qreal iconOpacity() const;
    void setIconOpacity(qreal opacity);
    bool iconGlow() const;
    void setIconGlow(bool glow);
    bool autostart() const;
    void setAutostart(bool autostart);

Q_SIGNALS:
    void iconOpacityChanged();
    void iconGlowChanged();
    void autostartChanged();

private:
    QString m_autostartFile;
    QSettings m_settings;
};
