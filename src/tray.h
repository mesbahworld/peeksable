#pragma once

#include <QMenu>
#include <QSystemTrayIcon>

class PreviewStore;
class Remote;

/// The icon in the system tray. A click opens the main window, a middle click hides or shows the previews.
class Tray : public QObject
{
    Q_OBJECT

public:
    Tray(PreviewStore *previews, Remote *remote);

private:
    QMenu m_menu;
    QSystemTrayIcon m_icon;
};
