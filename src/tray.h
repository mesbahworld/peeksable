#pragma once

#include <QMenu>
#include <QSystemTrayIcon>

class PreviewStore;
class Remote;

/// The icon in the system tray: a click hides or shows the previews, the menu has the rest.
class Tray : public QObject
{
    Q_OBJECT

public:
    Tray(PreviewStore *previews, Remote *remote);

private:
    QMenu m_menu;
    QSystemTrayIcon m_icon;
};
