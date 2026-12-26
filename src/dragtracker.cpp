#include "dragtracker.h"

#include "relative-pointer-unstable-v1-client.h"

#include <QGuiApplication>

#include <linux/input-event-codes.h>

#include <cstring>
#include <utility>

namespace
{
// The first with wl_pointer.release. Its pointers send the five events handled below and no others.
constexpr uint32_t SeatVersion = 3;

zwp_relative_pointer_manager_v1 *s_manager = nullptr;
wl_seat *s_seat = nullptr;
bool s_hasPointer = false;
QList<DragTracker *> s_trackers;

const wl_seat_listener s_seatListener{
    // Changes when a mouse is plugged in or wakes up. Pointers from before are dead by then.
    .capabilities = [](void *, wl_seat *, uint32_t capabilities) {
        s_hasPointer = capabilities & WL_SEAT_CAPABILITY_POINTER;
        for (DragTracker *tracker : std::as_const(s_trackers)) {
            tracker->updatePointer();
        }
    },
    .name = [](void *, wl_seat *, const char *) {},
};

const wl_registry_listener s_registryListener{
    .global = [](void *, wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
        if (!s_manager && std::strcmp(interface, zwp_relative_pointer_manager_v1_interface.name) == 0) {
            s_manager = static_cast<zwp_relative_pointer_manager_v1 *>(
                wl_registry_bind(registry, name, &zwp_relative_pointer_manager_v1_interface, 1));
        } else if (!s_seat && std::strcmp(interface, wl_seat_interface.name) == 0 && version >= SeatVersion) {
            s_seat = static_cast<wl_seat *>(wl_registry_bind(registry, name, &wl_seat_interface, SeatVersion));
            wl_seat_add_listener(s_seat, &s_seatListener, nullptr);
        }
    },
    .global_remove = [](void *, wl_registry *, uint32_t) {},
};

const wl_pointer_listener s_pointerListener{
    .enter = [](void *, wl_pointer *, uint32_t, wl_surface *, wl_fixed_t, wl_fixed_t) {},
    .leave = [](void *, wl_pointer *, uint32_t, wl_surface *) {},
    .motion = [](void *, wl_pointer *, uint32_t, wl_fixed_t, wl_fixed_t) {},
    .button = [](void *data, wl_pointer *, uint32_t, uint32_t, uint32_t button, uint32_t state) {
        if (button == BTN_LEFT) {
            static_cast<DragTracker *>(data)->handleButton(state == WL_POINTER_BUTTON_STATE_PRESSED);
        }
    },
    .axis = [](void *, wl_pointer *, uint32_t, uint32_t, wl_fixed_t) {},
};

const zwp_relative_pointer_v1_listener s_motionListener{
    .relative_motion = [](void *data, zwp_relative_pointer_v1 *, uint32_t, uint32_t, wl_fixed_t dx, wl_fixed_t dy, wl_fixed_t, wl_fixed_t) {
        static_cast<DragTracker *>(data)->handleMotion({wl_fixed_to_double(dx), wl_fixed_to_double(dy)});
    },
};
}

DragTracker::DragTracker(QObject *parent)
    : QObject(parent)
{
    s_trackers.append(this);
    // The replies arrive through Qt's own Wayland event queue, long before the first drag.
    static wl_registry *registry = nullptr;
    if (const auto wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>(); wayland && !registry) {
        registry = wl_display_get_registry(wayland->display());
        wl_registry_add_listener(registry, &s_registryListener, nullptr);
    }
}

DragTracker::~DragTracker()
{
    s_trackers.removeOne(this);
    setActive(false);
}

bool DragTracker::active() const
{
    return m_active;
}

void DragTracker::setActive(bool active)
{
    if (m_active == active) {
        return;
    }
    m_active = active;
    updatePointer();
    Q_EMIT activeChanged();
}

void DragTracker::updatePointer()
{
    const bool wanted = m_active && s_hasPointer && s_manager;
    if (wanted == (m_pointer != nullptr)) {
        return;
    }
    m_pressed = m_started = false;
    m_pending.clear();
    if (wanted) {
        m_pointer = wl_seat_get_pointer(s_seat);
        wl_pointer_add_listener(m_pointer, &s_pointerListener, this);
        m_relativePointer = zwp_relative_pointer_manager_v1_get_relative_pointer(s_manager, m_pointer);
        zwp_relative_pointer_v1_add_listener(m_relativePointer, &s_motionListener, this);
    } else {
        zwp_relative_pointer_v1_destroy(std::exchange(m_relativePointer, nullptr));
        wl_pointer_release(std::exchange(m_pointer, nullptr));
    }
}

void DragTracker::start()
{
    // The press itself is missed if the tracker was turned on only just before.
    m_pressed = true;
    m_started = true;
    const QList<QPointF> pending = std::exchange(m_pending, {});
    for (const QPointF &delta : pending) {
        Q_EMIT moved(delta.x(), delta.y());
    }
}

void DragTracker::handleButton(bool pressed)
{
    m_pressed = pressed;
    if (pressed) {
        m_started = false;
        m_pending.clear();
    }
}

void DragTracker::handleMotion(QPointF delta)
{
    if (!m_pressed) {
        return;
    }
    if (m_started) {
        Q_EMIT moved(delta.x(), delta.y());
    } else {
        m_pending.append(delta);
    }
}
