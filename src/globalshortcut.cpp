#include "globalshortcut.h"

#include <KGlobalAccel>
#include <KGlobalShortcutInfo>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace
{
const QString s_component = u"peeksable"_s;

bool isFree(const QKeySequence &sequence)
{
    const QList<KGlobalShortcutInfo> users = KGlobalAccel::globalShortcutsByKey(sequence);
    return std::ranges::all_of(users, [](const KGlobalShortcutInfo &info) {
        return info.componentUniqueName() == s_component;
    });
}
}

GlobalShortcut::GlobalShortcut(QObject *parent)
    : QObject(parent)
{
    m_action.setObjectName(u"toggle-previews"_s);
    m_action.setText(tr("Show or Hide Previews"));
    m_action.setProperty("componentName", s_component);
    m_action.setProperty("componentDisplayName", u"Peeksable"_s);
    connect(&m_action, &QAction::triggered, this, &GlobalShortcut::triggered);
    connect(KGlobalAccel::self(), &KGlobalAccel::globalShortcutChanged, this, [this](QAction *action) {
        if (action == &m_action) {
            Q_EMIT textChanged();
        }
    });

    // The first one that nothing else uses. This is only a default: a shortcut that was
    // chosen before, or changed in System Settings, is kept.
    const QList<QKeySequence> candidates{
        QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_P),
        QKeySequence(Qt::META | Qt::CTRL | Qt::Key_P),
        QKeySequence(Qt::META | Qt::SHIFT | Qt::Key_V),
    };
    const auto free = std::ranges::find_if(candidates, isFree);
    const QList<QKeySequence> shortcut = free == candidates.end() ? QList<QKeySequence>() : QList<QKeySequence>{*free};
    KGlobalAccel::self()->setDefaultShortcut(&m_action, shortcut);
    KGlobalAccel::self()->setShortcut(&m_action, shortcut);
}

QString GlobalShortcut::text() const
{
    const QList<QKeySequence> shortcuts = KGlobalAccel::self()->shortcut(&m_action);
    return shortcuts.isEmpty() ? QString() : shortcuts.constFirst().toString(QKeySequence::NativeText);
}
