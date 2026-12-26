#pragma once

#include <QAction>
#include <qqmlregistration.h>

/// The keyboard shortcut that hides or shows the previews from any application.
class GlobalShortcut : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    /// The current shortcut as text; empty if there is none.
    Q_PROPERTY(QString text READ text NOTIFY textChanged)

public:
    explicit GlobalShortcut(QObject *parent = nullptr);

    QString text() const;

Q_SIGNALS:
    void textChanged();
    void triggered();

private:
    QAction m_action;
};
