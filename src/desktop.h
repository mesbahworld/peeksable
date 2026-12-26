#pragma once

#include <QObject>
#include <QRect>
#include <QVariantList>
#include <qqmlregistration.h>

/// What Peeksable asks of KWin and Plasma over D-Bus.
class Desktop : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    using QObject::QObject;

    /// The part of a screen that panels leave free, relative to the screen.
    Q_INVOKABLE QRect freeArea(const QString &screenName, const QRect &screenGeometry) const;

    /**
     * Stacks our own surfaces, given their rectangles from back to front.
     *
     * Wayland has no request for this. KWin's scripting interface does, but it does not know which
     * preview a surface belongs to, so they are told apart by where they are.
     */
    Q_INVOKABLE void raise(const QVariantList &rects);
};
