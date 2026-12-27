#include "idle_inhibitor.h"

#include <QWindow>

#if FREESBEE_MEDIA_HAS_WAYLAND
#include <QGuiApplication>
#include <QtWaylandClient/QWaylandClientExtensionTemplate>
#include <qpa/qplatformnativeinterface.h>

#include "qwayland-idle-inhibit-unstable-v1.h"

namespace {

class InhibitManager : public QWaylandClientExtensionTemplate<InhibitManager>,
                       public QtWayland::zwp_idle_inhibit_manager_v1
{
public:
    InhibitManager() : QWaylandClientExtensionTemplate(1) {}
    ~InhibitManager() override
    {
        if (isActive())
            destroy();
    }
};

InhibitManager *manager()
{
    static InhibitManager *instance = [] {
        auto *m = new InhibitManager;
        m->setParent(qGuiApp);
        return m;
    }();
    return instance;
}

wl_surface *surfaceOf(QWindow *window)
{
    if (!window || !window->handle())
        return nullptr;
    QPlatformNativeInterface *native = QGuiApplication::platformNativeInterface();
    if (!native)
        return nullptr;
    return static_cast<wl_surface *>(native->nativeResourceForWindow("surface", window));
}

} // namespace

struct IdleInhibitor::Inhibitor : public QtWayland::zwp_idle_inhibitor_v1
{
    explicit Inhibitor(::zwp_idle_inhibitor_v1 *object) : zwp_idle_inhibitor_v1(object) {}
    ~Inhibitor() override { destroy(); }
};
#else
struct IdleInhibitor::Inhibitor
{
};
#endif

IdleInhibitor::IdleInhibitor(QObject *parent)
    : QObject(parent)
{
#if FREESBEE_MEDIA_HAS_WAYLAND
    if (QGuiApplication::platformName().startsWith(QLatin1String("wayland")))
        connect(manager(), &QWaylandClientExtension::activeChanged, this, &IdleInhibitor::apply);
#endif
}

IdleInhibitor::~IdleInhibitor() = default;

void IdleInhibitor::setWindow(QWindow *window)
{
    if (m_window == window)
        return;
    if (m_window)
        disconnect(m_window, nullptr, this, nullptr);
    m_inhibitor.reset(); // it belongs to the old surface
    m_window = window;
    if (m_window) {
        // A hidden window loses its surface: ask again once it is shown.
        connect(m_window, &QWindow::visibleChanged, this, [this]() {
            m_inhibitor.reset();
            apply();
        });
    }
    apply();
}

void IdleInhibitor::setActive(bool active)
{
    if (m_wanted == active)
        return;
    m_wanted = active;
    apply();
}

void IdleInhibitor::apply()
{
    const bool wasActive = isActive();
#if FREESBEE_MEDIA_HAS_WAYLAND
    if (!m_wanted || !m_window || !m_window->isVisible()) {
        m_inhibitor.reset();
    } else if (!m_inhibitor && QGuiApplication::platformName().startsWith(QLatin1String("wayland"))
               && manager()->isActive()) {
        if (wl_surface *surface = surfaceOf(m_window))
            m_inhibitor = std::make_unique<Inhibitor>(manager()->create_inhibitor(surface));
    }
#else
    m_inhibitor.reset();
#endif
    if (wasActive != isActive())
        emit activeChanged();
}
