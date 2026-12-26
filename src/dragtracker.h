#pragma once

#include <QList>
#include <QObject>
#include <QPointF>
#include <qqmlregistration.h>

struct wl_pointer;
struct zwp_relative_pointer_v1;

/**
 * Reports how far the pointer travels during a drag, independent of any window.
 *
 * Previews are layer-shell surfaces, which the compositor does not move for us. Ordinary pointer
 * events are relative to the very surface being moved, and moves are applied asynchronously, so
 * dragging by those makes a window jitter. Pointer deltas do not have that problem.
 *
 * Qt delivers button presses later than these deltas. The tracker therefore watches the button
 * itself and keeps the deltas that follow a press until start() is called for it.
 */
class DragTracker : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    /// Turn it on when the pointer enters, or the first movements after a press can be missed.
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)

public:
    explicit DragTracker(QObject *parent = nullptr);
    ~DragTracker() override;

    bool active() const;
    void setActive(bool active);

    /// Reports everything since the last press, and from then on every movement until the release.
    Q_INVOKABLE void start();

    /// Follows the mouse only while active, and only while there is one.
    void updatePointer();
    void handleButton(bool pressed);
    void handleMotion(QPointF delta);

Q_SIGNALS:
    void activeChanged();
    void moved(qreal dx, qreal dy);

private:
    wl_pointer *m_pointer = nullptr;
    zwp_relative_pointer_v1 *m_relativePointer = nullptr;
    QList<QPointF> m_pending;
    bool m_active = false;
    bool m_pressed = false;
    bool m_started = false;
};
