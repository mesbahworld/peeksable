#include "dragtracker.h"

#include "relative-pointer-unstable-v1-client.h"

#include <QGuiApplication>

#include <linux/input-event-codes.h>

#include <cstring>

namespace
{
zwp_relative_pointer_manager_v1 *s_manager = nullptr;

const wl_registry_listener s_registryListener{
    .global = [](void *, wl_registry *registry, uint32_t name, const char *interface, uint32_t) {
        if (!s_manager && std::strcmp(interface, zwp_relative_pointer_manager_v1_interface.name) == 0) {
            s_manager = static_cast<zwp_relative_pointer_manager_v1 *>(
                wl_registry_bind(registry, name, &zwp_relative_pointer_manager_v1_interface, 1));
        }
    },
    .global_remove = [](void *, wl_registry *, uint32_t) {},
};

const zwp_relative_pointer_v1_listener s_motionListener{
    .relative_motion = [](void *data, zwp_relative_pointer_v1 *, uint32_t, uint32_t, wl_fixed_t dx, wl_fixed_t dy, wl_fixed_t, wl_fixed_t) {
        static_cast<DragTracker *>(data)->handleMotion({wl_fixed_to_double(dx), wl_fixed_to_double(dy)});
    },
};

// A dispatcher instead of a listener: a listener has to handle every event of whichever
// wl_pointer version the compositor offers, and only the button matters here.
int dispatchPointer(const void *, void *proxy, uint32_t opcode, const wl_message *message, wl_argument *arguments)
{
    if (std::strcmp(message->name, "button") == 0 && arguments[2].u == BTN_LEFT) {
        auto tracker = static_cast<DragTracker *>(wl_proxy_get_user_data(static_cast<wl_proxy *>(proxy)));
        tracker->handleButton(arguments[3].u == WL_POINTER_BUTTON_STATE_PRESSED);
    }
    Q_UNUSED(opcode)
    return 0;
}

QNativeInterface::QWaylandApplication *waylandApplication()
{
    return qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
}
}

DragTracker::DragTracker(QObject *parent)
    : QObject(parent)
{
    // The reply arrives through Qt's own Wayland event queue, long before the first drag.
    static wl_registry *registry = nullptr;
    if (const auto wayland = waylandApplication(); wayland && !registry) {
        registry = wl_display_get_registry(wayland->display());
        wl_registry_add_listener(registry, &s_registryListener, nullptr);
    }
}

DragTracker::~DragTracker()
{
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
    m_pressed = m_started = false;
    m_pending.clear();

    if (m_pointer) {
        zwp_relative_pointer_v1_destroy(m_relativePointer);
        if (wl_pointer_get_version(m_pointer) >= WL_POINTER_RELEASE_SINCE_VERSION) {
            wl_pointer_release(m_pointer);
        } else {
            wl_pointer_destroy(m_pointer);
        }
        m_relativePointer = nullptr;
        m_pointer = nullptr;
    }
    const auto wayland = waylandApplication();
    if (active && s_manager && wayland && wayland->pointer()) {
        m_pointer = wl_seat_get_pointer(wayland->seat());
        wl_proxy_add_dispatcher(reinterpret_cast<wl_proxy *>(m_pointer), dispatchPointer, nullptr, this);
        m_relativePointer = zwp_relative_pointer_manager_v1_get_relative_pointer(s_manager, m_pointer);
        zwp_relative_pointer_v1_add_listener(m_relativePointer, &s_motionListener, this);
    }
    Q_EMIT activeChanged();
}

void DragTracker::start()
{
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
