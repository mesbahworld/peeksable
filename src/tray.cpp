#include "tray.h"

#include "previewstore.h"
#include "remote.h"

using namespace Qt::StringLiterals;

Tray::Tray(PreviewStore *previews, Remote *remote)
    : m_icon(QIcon::fromTheme(u"view-preview"_s))
{
    QAction *toggle = m_menu.addAction(QString(), remote, &Remote::toggle);
    m_menu.addAction(tr("Choose Windows…"), remote, &Remote::choose);
    m_menu.addSeparator();
    m_menu.addAction(tr("Quit"), remote, &Remote::quit);

    const auto update = [=] {
        toggle->setText(previews->hidden() ? tr("Show Previews") : tr("Hide Previews"));
        toggle->setEnabled(previews->count() > 0);
    };
    connect(previews, &PreviewStore::hiddenChanged, toggle, update);
    connect(previews, &PreviewStore::countChanged, toggle, update);
    update();

    connect(&m_icon, &QSystemTrayIcon::activated, this, [=](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger) {
            previews->count() > 0 ? remote->toggle() : remote->choose();
        }
    });
    m_icon.setToolTip(u"Peeksable"_s);
    m_icon.setContextMenu(&m_menu);
    m_icon.show();
}
