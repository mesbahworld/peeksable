#include "tray.h"

#include "previewstore.h"
#include "remote.h"

using namespace Qt::StringLiterals;

Tray::Tray(PreviewStore *previews, Remote *remote)
    : m_icon(QIcon::fromTheme(u"io.github.mesbahworld.peeksable-symbolic"_s, QIcon::fromTheme(u"view-preview"_s)))
{
    const auto open = [=] {
        remote->open();
    };
    m_menu.addAction(QIcon::fromTheme(u"view-preview"_s), tr("Open Peeksable"), this, open);
    m_menu.addSeparator();
    QAction *toggle = m_menu.addAction(QString(), remote, &Remote::toggle);
    QAction *minimize = m_menu.addAction(QIcon::fromTheme(u"window-minimize"_s), tr("Minimize All"), this, [=] {
        previews->setAllMinimized(true);
    });
    QAction *restore = m_menu.addAction(QIcon::fromTheme(u"window-maximize"_s), tr("Restore All"), this, [=] {
        previews->setAllMinimized(false);
    });
    QMenu *organize = m_menu.addMenu(QIcon::fromTheme(u"view-grid"_s), tr("Organize"));
    const auto add = [=](const QString &text, const QString &icon, const QString &layout) {
        organize->addAction(QIcon::fromTheme(icon), text, remote, [=] {
            remote->organize(layout);
        });
    };
    add(tr("Right Edge"), u"align-horizontal-right"_s, u"right"_s);
    add(tr("Left Edge"), u"align-horizontal-left"_s, u"left"_s);
    add(tr("Bottom Edge"), u"align-vertical-bottom"_s, u"bottom"_s);
    add(tr("Top Edge"), u"align-vertical-top"_s, u"top"_s);
    add(tr("Grid"), u"view-grid"_s, u"grid"_s);
    add(tr("Stack"), u"object-order-front"_s, u"stack"_s);
    m_menu.addSeparator();
    m_menu.addAction(QIcon::fromTheme(u"application-exit"_s), tr("Quit"), remote, &Remote::quit);

    const auto update = [=] {
        toggle->setText(previews->hidden() ? tr("Show Previews") : tr("Hide Previews"));
        toggle->setIcon(QIcon::fromTheme(previews->hidden() ? u"view-visible"_s : u"view-hidden"_s));
        for (QAction *action : {toggle, minimize, restore, organize->menuAction()}) {
            action->setEnabled(previews->count() > 0);
        }
    };
    connect(previews, &PreviewStore::hiddenChanged, toggle, update);
    connect(previews, &PreviewStore::countChanged, toggle, update);
    update();

    connect(&m_icon, &QSystemTrayIcon::activated, this, [=](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger) {
            open();
        } else if (reason == QSystemTrayIcon::MiddleClick) {
            remote->toggle();
        }
    });
    m_icon.setToolTip(u"Peeksable"_s);
    m_icon.setContextMenu(&m_menu);
    m_icon.show();
}
