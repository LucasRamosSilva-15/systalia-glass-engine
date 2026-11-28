#include "WaylibCompositorAdapter.hpp"
#include "WaylibWindowController.hpp"

#include "AppRegistryService.hpp"
#include "InputDeviceManager.hpp"
#include "LiquidTilingService.hpp"
#include "LogindSessionService.hpp"
#include "NotificationServer.hpp"
#include "ProcessLauncherService.hpp"
#include "SystemControlService.hpp"
#include "SystemTelemetryService.hpp"
#include "WorkspaceManagerService.hpp"

#include <wbackend.h>
#include <wcursor.h>
#include <wcursorshapemanagerv1.h>
#include <winputdevice.h>
#include <woutput.h>
#include <woutputrenderwindow.h>
#include <wquickcursor.h>
#include <wrenderhelper.h>
#include <wseat.h>
#include <wserver.h>
#include <wsocket.h>
#include <wxdgdecorationmanager.h>
#include <wxdgshell.h>
#include <wxwayland.h>

#include <wlr_all.h>
extern "C" {
#define static
#include <wlr/backend/drm.h>
#include <wlr/backend/headless.h>
#include <wlr/backend/libinput.h>
#include <wlr/backend/multi.h>
#include <wlr/backend/session.h>
#include <wlr/backend/wayland.h>
#include <wlr/types/wlr_xdg_activation_v1.h>
#undef static
}

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QKeyEvent>
#include <QJSEngine>
#include <QQmlEngine>
#include <QStandardPaths>

WAYLIB_SERVER_USE_NAMESPACE

namespace Systalia::Compositor::WaylibBackend {

namespace {

class SessionEmergencyEventFilter final : public WSeatEventFilter {
public:
    explicit SessionEmergencyEventFilter(WaylibCompositorAdapter *adapter,
                                         LogindSessionService *logind = nullptr)
        : WSeatEventFilter(adapter)
        , m_adapter(adapter)
        , m_logind(logind) {}

    void setLogindService(LogindSessionService *logind) { m_logind = logind; }

protected:
    bool beforeHandleEvent(WSeat *, WSurface *, QObject *, QObject *, QInputEvent *event) override {
        return handleKeyEvent(event);
    }

    bool beforeDisposeEvent(WSeat *, QWindow *, QInputEvent *event) override {
        return handleKeyEvent(event);
    }

private:
    bool handleKeyEvent(QInputEvent *event) {
        if (!event || event->type() != QEvent::KeyPress) {
            return false;
        }
        const auto *ke = static_cast<const QKeyEvent *>(event);
        int targetVt = 0;
        bool requestQuit = false;
        if (!WaylibCompositorAdapter::evaluateSessionEmergencyShortcut(
                ke->modifiers(), static_cast<quint32>(ke->key()), &targetVt, &requestQuit)) {
            return false;
        }
        if (requestQuit) {
            qWarning() << "[SGE-WAYLIB] Atalho de emergência Ctrl+Alt+Backspace acionado; encerrando compositor.";
            QCoreApplication::quit();
            return true;
        }
        if (targetVt > 0 && m_logind) {
            qInfo() << "[SGE-WAYLIB] Atalho de emergência Ctrl+Alt+F" << targetVt << "acionado.";
            m_logind->switchToVt(targetVt);
            return true;
        }
        return false;
    }

    QPointer<WaylibCompositorAdapter> m_adapter;
    QPointer<LogindSessionService> m_logind;
};

} // namespace

void WaylibCompositorAdapter::registerQmlTypes() {
    static bool registered = false;
    if (registered) {
        return;
    }
    registered = true;

    qmlRegisterType<WaylibWindowController>("Systalia.Engine", 1, 0, "WaylibWindowController");
    qmlRegisterSingletonType<SystemTelemetryService>(
        "Systalia.System", 1, 0, "SystemTelemetry",
        [](QQmlEngine *, QJSEngine *) -> QObject * {
            return new SystemTelemetryService();
        });
    qmlRegisterSingletonType<ProcessLauncherService>(
        "Systalia.System", 1, 0, "ProcessLauncher",
        [](QQmlEngine *, QJSEngine *) -> QObject * {
            return new ProcessLauncherService();
        });
    qmlRegisterSingletonType<SystemControlService>(
        "Systalia.System", 1, 0, "SystemControl",
        [](QQmlEngine *, QJSEngine *) -> QObject * {
            return new SystemControlService();
        });
    qmlRegisterSingletonType<WorkspaceManagerService>(
        "Systalia.System", 1, 0, "WorkspaceManager",
        [](QQmlEngine *, QJSEngine *) -> QObject * {
            return new WorkspaceManagerService();
        });
    qmlRegisterSingletonType<LiquidTilingService>(
        "Systalia.System", 1, 0, "LiquidTiling",
        [](QQmlEngine *, QJSEngine *) -> QObject * {
            return new LiquidTilingService();
        });
    qmlRegisterSingletonType<AppRegistryService>(
        "Systalia.System", 1, 0, "AppRegistry",
        [](QQmlEngine *, QJSEngine *) -> QObject * {
            return new AppRegistryService();
        });
    qmlRegisterSingletonType<NotificationServer>(
        "Systalia.System", 1, 0, "Notifications",
        [](QQmlEngine *, QJSEngine *) -> QObject * {
            return new NotificationServer();
        });
}

WaylibCompositorAdapter::WaylibCompositorAdapter(QObject *parent)
    : QObject(parent),
      m_server(new WServer(this)),
      m_outputAdapter(new WaylibOutputAdapter(m_server, this)),
      m_surfaceAdapter(new WaylibSurfaceAdapter(this)),
      m_cursor(new WCursor(this)) {
    m_seat = m_server->attach<WSeat>();
    m_seat->setEventFilter(new SessionEmergencyEventFilter(this));
    m_cursor->setCursor(QCursor(Qt::ArrowCursor));
    m_cursor->setVisible(true);
    m_seat->setCursor(m_cursor);
    m_cursor->setLayout(m_outputAdapter->outputLayout());
    m_surfaceAdapter->attachServer(m_server.data());
    m_surfaceAdapter->attachSeat(m_seat.data());
    m_surfaceAdapter->attachOutputAdapter(m_outputAdapter.data());
    connect(m_outputAdapter, &WaylibOutputAdapter::outputReady,
            this, &WaylibCompositorAdapter::bindCursorToOutput);
    connect(m_cursor, &WCursor::cursorChanged,
            this, &WaylibCompositorAdapter::updateCursorShapeKey);
    connect(m_cursor, &WCursor::requestedCursorShapeChanged,
            this, &WaylibCompositorAdapter::updateCursorShapeKey);
    connect(m_cursor, &WCursor::requestedCursorSurfaceChanged,
            this, &WaylibCompositorAdapter::updateCursorShapeKey);
}

WaylibCompositorAdapter::~WaylibCompositorAdapter() {
    shutdown();
}

WaylibCompositorAdapter::EnvironmentSnapshot WaylibCompositorAdapter::captureCurrentEnvironmentSnapshot() {
    EnvironmentSnapshot snap;
    snap.hasWaylandDisplay = !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY");
    snap.hasX11Display = !qEnvironmentVariableIsEmpty("DISPLAY");
    snap.sessionType = qEnvironmentVariable("XDG_SESSION_TYPE").trimmed().toLower();
    return snap;
}

WaylibCompositorAdapter::DrmSessionSnapshot WaylibCompositorAdapter::captureDrmSessionSnapshot(
    const LogindSessionService *logind) {
    DrmSessionSnapshot snap;
    snap.env = captureCurrentEnvironmentSnapshot();
    snap.logindAvailable = (logind != nullptr);
    snap.logindSessionActive = logind ? logind->isSessionActive() : false;
    snap.logindHasSessionControl = logind ? logind->hasSessionControl() : false;
    snap.virtualTerminal = qEnvironmentVariableIntValue("XDG_VTNR");
    snap.hasDrmDevice = !InputDeviceManager::discoverPrimaryDrmDevice().isEmpty();
    return snap;
}

WaylibCompositorAdapter::BackendMode WaylibCompositorAdapter::resolveEffectiveBackendMode(
    BackendMode requested,
    const EnvironmentSnapshot &env) noexcept {
    if (requested != BackendMode::Auto) {
        return requested;
    }
    if (env.hasWaylandDisplay || env.hasX11Display) {
        return BackendMode::NestedWayland;
    }
    return BackendMode::DrmKms;
}

bool WaylibCompositorAdapter::evaluateDrmPreconditions(
    const DrmSessionSnapshot &snapshot,
    QString *reasonOut) {
    if (snapshot.env.hasWaylandDisplay
        || snapshot.env.hasX11Display
        || snapshot.env.sessionType == QStringLiteral("wayland")
        || snapshot.env.sessionType == QStringLiteral("x11")) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Sessão gráfica ativa detectada (WAYLAND_DISPLAY/DISPLAY/XDG_SESSION_TYPE); execução DRM/KMS bare-metal bloqueada para evitar conflito de DRM master.");
        }
        return false;
    }
    if (!snapshot.logindAvailable || !snapshot.logindSessionActive || !snapshot.logindHasSessionControl) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Sessão logind bare-metal inativa ou sem TakeControl; DRM/KMS não autorizado.");
        }
        return false;
    }
    if (!snapshot.hasDrmDevice) {
        if (reasonOut) {
            *reasonOut = QStringLiteral("Nenhum dispositivo DRM (/dev/dri/card*) disponível para modo bare-metal.");
        }
        return false;
    }
    if (reasonOut) {
        reasonOut->clear();
    }
    return true;
}

bool WaylibCompositorAdapter::evaluateSessionEmergencyShortcut(
    Qt::KeyboardModifiers modifiers,
    quint32 key,
    int *targetVtOut,
    bool *requestQuitOut) noexcept {
    if (targetVtOut) {
        *targetVtOut = 0;
    }
    if (requestQuitOut) {
        *requestQuitOut = false;
    }
    const bool ctrlAlt = (modifiers & Qt::ControlModifier) && (modifiers & Qt::AltModifier);
    if (!ctrlAlt) {
        return false;
    }
    if (key == Qt::Key_Backspace) {
        if (requestQuitOut) {
            *requestQuitOut = true;
        }
        return true;
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F12) {
        if (targetVtOut) {
            *targetVtOut = static_cast<int>(key - Qt::Key_F1) + 1;
        }
        return true;
    }
    return false;
}

void WaylibCompositorAdapter::setRequestedBackendMode(BackendMode mode) {
    if (m_requestedBackendMode == mode) {
        return;
    }
    m_requestedBackendMode = mode;
    Q_EMIT backendModeChanged();
}

void WaylibCompositorAdapter::attachLogindSessionService(LogindSessionService *logind) {
    m_logindService = logind;
    if (m_seat) {
        if (auto *filter = dynamic_cast<SessionEmergencyEventFilter *>(m_seat->eventFilter())) {
            filter->setLogindService(logind);
        }
    }
}

InputDeviceManager *WaylibCompositorAdapter::inputDeviceManager() const noexcept {
    return m_inputManager.data();
}

void WaylibCompositorAdapter::attachInputDeviceManager(InputDeviceManager *inputManager) {
    m_inputManager = inputManager;
    if (m_inputManager) {
        m_inputManager->attachCompositor(this);
        if (m_outputAdapter && m_outputAdapter->primaryOutputSize().isValid()) {
            m_inputManager->setKmsDisplayBounds(QRect(QPoint(0, 0), m_outputAdapter->primaryOutputSize()));
        }
    }
}

bool WaylibCompositorAdapter::initialize(WOutputRenderWindow *window,
                                         QQmlEngine *qmlEngine,
                                         BackendMode mode,
                                         const QString &requestedSocketName) {
    if (m_running) {
        return true;
    }
    if (!window || !qmlEngine) {
        m_lastError = QStringLiteral("WOutputRenderWindow ou QQmlEngine inválido para inicializar Waylib.");
        return false;
    }

    setRequestedBackendMode(mode);
    const EnvironmentSnapshot envSnap = captureCurrentEnvironmentSnapshot();
    const BackendMode effectiveMode = resolveEffectiveBackendMode(mode, envSnap);

    if (effectiveMode == BackendMode::Headless) {
        m_activeBackendKind = QStringLiteral("headless");
    } else if (effectiveMode == BackendMode::NestedWayland) {
        if (!envSnap.hasWaylandDisplay) {
            m_lastError = QStringLiteral("WAYLAND_DISPLAY ausente para modo nested Wayland.");
            return false;
        }
        m_activeBackendKind = QStringLiteral("nested-wayland");
    } else {
        const DrmSessionSnapshot drmSnap = captureDrmSessionSnapshot(m_logindService.data());
        QString reason;
        if (!evaluateDrmPreconditions(drmSnap, &reason)) {
            m_lastError = reason;
            return false;
        }
        m_activeBackendKind = QStringLiteral("drm-kms");
    }
    Q_EMIT backendModeChanged();

    m_backend = m_server->attach<WBackend>();
    m_xdgShell = m_server->attach<WXdgShell>(5);
    m_xdgDecorationManager = m_server->attach<WXdgDecorationManager>();
    m_xdgDecorationManager->setPreferredMode(WXdgDecorationManager::Server);
    if (!m_server->findInterface<WCursorShapeManagerV1>()) {
        m_server->attach<WCursorShapeManagerV1>();
    }
    m_surfaceAdapter->attachXdgShell(m_xdgShell);

    {
        struct ScopedWlrBackends {
            bool hadPrev = qEnvironmentVariableIsSet("WLR_BACKENDS");
            QByteArray prev = qgetenv("WLR_BACKENDS");
            explicit ScopedWlrBackends(const char *val) { qputenv("WLR_BACKENDS", val); }
            ~ScopedWlrBackends() {
                if (hadPrev) {
                    qputenv("WLR_BACKENDS", prev);
                } else {
                    qunsetenv("WLR_BACKENDS");
                }
            }
        } scopedBackends(effectiveMode == BackendMode::Headless
                             ? "headless"
                             : (effectiveMode == BackendMode::NestedWayland ? "wayland" : "drm,libinput"));
        m_server->start();
    }
    if (!m_server->isRunning() || !m_server->handle() || !m_backend || !m_backend->handle()) {
        m_lastError = QStringLiteral("WServer::start() falhou ao criar wl_display/WBackend.");
        shutdown();
        return false;
    }

    // Substitui quaisquer child backends por criação explícita C++ sem qputenv("WLR_BACKENDS")
    wl_event_loop *eventLoop = wl_display_get_event_loop(m_server->handle());
    wlr_backend *explicitChildBackend = nullptr;
    if (wlr_backend_is_multi(m_backend->handle())) {
        QList<wlr_backend *> existingChildren;
        wlr_multi_for_each_backend(
            m_backend->handle(),
            [](wlr_backend *sub, void *data) {
                static_cast<QList<wlr_backend *> *>(data)->append(sub);
            },
            &existingChildren);
        for (wlr_backend *sub : existingChildren) {
            wlr_multi_backend_remove(m_backend->handle(), sub);
            wlr_backend_destroy(sub);
        }

        if (effectiveMode == BackendMode::Headless) {
            explicitChildBackend = wlr_headless_backend_create(eventLoop);
        } else if (effectiveMode == BackendMode::NestedWayland) {
            explicitChildBackend = wlr_wl_backend_create(eventLoop, nullptr);
        } else {
            // DrmKms aprovado em TTY bare-metal: cria sessão libseat + backend DRM + backend libinput explícitos
            wlr_session *session = wlr_session_create(eventLoop);
            if (!session) {
                m_lastError = QStringLiteral("wlr_session_create() falhou ao adquirir sessão libseat.");
                shutdown();
                return false;
            }
            const QString drmPath = InputDeviceManager::discoverPrimaryDrmDevice();
            wlr_device *drmDev = drmPath.isEmpty() ? nullptr
                                                   : wlr_session_open_file(session, drmPath.toUtf8().constData());
            wlr_backend *drmBackend = drmDev ? wlr_drm_backend_create(session, drmDev, nullptr) : nullptr;
            wlr_backend *libinputBackend = wlr_libinput_backend_create(session);
            if (!drmBackend || !wlr_multi_backend_add(m_backend->handle(), drmBackend)) {
                if (drmBackend) {
                    wlr_backend_destroy(drmBackend);
                }
                if (libinputBackend) {
                    wlr_backend_destroy(libinputBackend);
                }
                m_lastError = QStringLiteral("Falha ao criar backend DRM explícito em modo bare-metal.");
                shutdown();
                return false;
            }
            if (libinputBackend && !wlr_multi_backend_add(m_backend->handle(), libinputBackend)) {
                wlr_backend_destroy(libinputBackend);
            }
            explicitChildBackend = drmBackend;
        }
        if ((effectiveMode == BackendMode::Headless || effectiveMode == BackendMode::NestedWayland)
            && (!explicitChildBackend || !wlr_multi_backend_add(m_backend->handle(), explicitChildBackend))) {
            if (explicitChildBackend) {
                wlr_backend_destroy(explicitChildBackend);
            }
            m_lastError = QStringLiteral("Falha na criação explícita do backend wlroots em C++.");
            shutdown();
            return false;
        }
    }

    m_socket = new WSocket(false, this);
    bool socketOk = false;
    if (!requestedSocketName.isEmpty()) {
        const QString runtimeDir = qEnvironmentVariable("XDG_RUNTIME_DIR");
        const QString fullPath = QFileInfo(requestedSocketName).isAbsolute()
                                     ? requestedSocketName
                                     : (runtimeDir.isEmpty()
                                            ? QDir::tempPath() + QLatin1Char('/') + requestedSocketName
                                            : runtimeDir + QLatin1Char('/') + requestedSocketName);
        socketOk = m_socket->create(fullPath);
    } else {
        socketOk = m_socket->autoCreate();
    }
    if (!socketOk) {
        m_lastError = QStringLiteral("Falha ao criar socket Wayland isolado.");
        shutdown();
        return false;
    }
    m_server->addSocket(m_socket);
    m_socketName = QFileInfo(m_socket->fullServerName()).fileName();
    Q_EMIT socketNameChanged();

    m_renderer = WRenderHelper::createRenderer(m_backend->handle());
    if (!m_renderer) {
        m_lastError = QStringLiteral("WRenderHelper::createRenderer() falhou.");
        shutdown();
        return false;
    }

    m_cursor->setEventWindow(window);
    if (m_seat) {
        m_seat->setKeyboardFocusWindow(window);
    }

    m_outputAdapter->attachBackend(m_backend, window, qmlEngine);
    for (WInputDevice *existingDevice : m_backend->inputDeviceList()) {
        onInputAdded(existingDevice);
    }
    connect(m_backend, &WBackend::inputAdded, this, &WaylibCompositorAdapter::onInputAdded);
    connect(m_backend, &WBackend::inputRemoved, this, &WaylibCompositorAdapter::onInputRemoved);

    m_allocator = wlr_allocator_autocreate(m_backend->handle(), m_renderer);
    if (!m_allocator) {
        m_lastError = QStringLiteral("wlr_allocator_autocreate() falhou.");
        shutdown();
        return false;
    }

    wlr_renderer_init_wl_display(m_renderer, m_server->handle());
    m_compositor = wlr_compositor_create(m_server->handle(), 6, m_renderer);
    wlr_subcompositor_create(m_server->handle());
    wlr_viewporter_create(m_server->handle());
    wlr_data_device_manager_create(m_server->handle());
    wlr_primary_selection_v1_device_manager_create(m_server->handle());
    wlr_xdg_activation_v1_create(m_server->handle());
    wlr_fractional_scale_manager_v1_create(m_server->handle(), 1);
    wlr_text_input_manager_v3_create(m_server->handle());

    window->init(m_renderer, m_allocator);
    if (!wlr_backend_start(m_backend->handle())) {
        m_lastError = QStringLiteral("wlr_backend_start() falhou.");
        shutdown();
        return false;
    }

    if (explicitChildBackend && m_outputAdapter && m_outputAdapter->outputCount() == 0) {
        if (effectiveMode == BackendMode::Headless) {
            wlr_headless_add_output(explicitChildBackend, 1280, 760);
        } else if (effectiveMode == BackendMode::NestedWayland) {
            wlr_wl_output_create(explicitChildBackend);
        }
    }

    for (WInputDevice *postStartDevice : m_backend->inputDeviceList()) {
        onInputAdded(postStartDevice);
    }

    if (QStandardPaths::findExecutable(QStringLiteral("Xwayland")).isEmpty()) {
        qWarning() << "[SGE-WAYLIB] Binário Xwayland não encontrado; suporte X11 desabilitado.";
    } else {
        m_xwayland = m_server->attach<WXWayland>(m_compositor, false);
        if (m_xwayland) {
            m_xwayland->setSeat(m_seat.data());
            m_surfaceAdapter->attachXWayland(m_xwayland.data());
            const QPointer<WXWayland> safeXwayland(m_xwayland);
            connect(m_xwayland, &WXWayland::ready, this, [this, safeXwayland]() {
                if (!safeXwayland) {
                    return;
                }
                const QString display = QString::fromUtf8(safeXwayland->displayName());
                if (!m_xwaylandEnabled) {
                    m_xwaylandEnabled = true;
                    Q_EMIT xwaylandEnabledChanged();
                }
                if (m_xwaylandDisplayName != display) {
                    m_xwaylandDisplayName = display;
                    Q_EMIT xwaylandDisplayNameChanged();
                }
                qInfo() << "[SGE-WAYLIB] XWayland pronto em DISPLAY=" << m_xwaylandDisplayName;
            });
            const QString initialDisplay = QString::fromUtf8(m_xwayland->displayName());
            if (!initialDisplay.isEmpty()) {
                m_xwaylandEnabled = true;
                m_xwaylandDisplayName = initialDisplay;
                Q_EMIT xwaylandEnabledChanged();
                Q_EMIT xwaylandDisplayNameChanged();
            }
        }
    }

    m_running = true;
    Q_EMIT runningChanged();
    Q_EMIT initialized();
    qInfo() << "[SGE-WAYLIB] Compositor nested/headless iniciado no socket:" << m_socketName;
    return true;
}

void WaylibCompositorAdapter::shutdown() {
    const bool wasRunning = m_running;
    m_running = false;
    if (m_backend) {
        m_backend->disconnect(this);
        for (WInputDevice *device : m_backend->inputDeviceList()) {
            onInputRemoved(device);
        }
    }
    if (m_seat && m_seat->handle()) {
        m_seat->clearKeyboardFocusWindow();
    }
    if (m_cursor) {
        m_cursor->setEventWindow(nullptr);
    }
    if (m_xwayland) {
        m_xwayland->disconnect(this);
        m_xwayland.clear();
    }
    if (m_xwaylandEnabled) {
        m_xwaylandEnabled = false;
        Q_EMIT xwaylandEnabledChanged();
    }
    if (!m_xwaylandDisplayName.isEmpty()) {
        m_xwaylandDisplayName.clear();
        Q_EMIT xwaylandDisplayNameChanged();
    }
    if (m_surfaceAdapter) {
        m_surfaceAdapter->reset();
    }
    if (m_outputAdapter) {
        m_outputAdapter->reset();
    }

    if (m_socket) {
        m_socket->close();
        m_socket->deleteLater();
        m_socket.clear();
    }
    m_xdgDecorationManager.clear();
    m_xdgShell.clear();
    m_backend.clear();
    if (!m_socketName.isEmpty()) {
        m_socketName.clear();
        Q_EMIT socketNameChanged();
    }
    if (!m_activeBackendKind.isEmpty()) {
        m_activeBackendKind.clear();
        Q_EMIT backendModeChanged();
    }
    if (!m_attachedInputDevices.isEmpty()) {
        m_attachedInputDevices.clear();
        Q_EMIT inputDevicesChanged();
    }

    if (m_server && m_server->isRunning()) {
        m_server->stop();
    }
    if (m_allocator) {
        wlr_allocator_destroy(m_allocator);
        m_allocator = nullptr;
    }
    if (m_renderer) {
        wlr_renderer_destroy(m_renderer);
        m_renderer = nullptr;
    }
    m_compositor = nullptr;

    if (wasRunning) {
        Q_EMIT runningChanged();
        Q_EMIT stopped();
    }
}

void WaylibCompositorAdapter::onInputAdded(WInputDevice *device) {
    if (!m_seat || !device) {
        return;
    }
    if (!m_seat->deviceList().contains(device)) {
        m_seat->attachInputDevice(device);
    }
    if (device->type() == WInputDevice::Type::Keyboard && !m_seat->keyboard()) {
        m_seat->setKeyboard(device);
    }
    if (!m_attachedInputDevices.contains(device)) {
        m_attachedInputDevices.append(QPointer<WInputDevice>(device));
        Q_EMIT inputDevicesChanged();
    }
    if (m_inputManager && m_outputAdapter && m_outputAdapter->primaryOutputSize().isValid()) {
        m_inputManager->setKmsDisplayBounds(QRect(QPoint(0, 0), m_outputAdapter->primaryOutputSize()));
    }
    if (device->type() == WInputDevice::Type::Pointer) {
        if (WOutput *primary = m_outputAdapter->primaryOutput()) {
            bindCursorToOutput(primary);
        }
    }
}

void WaylibCompositorAdapter::bindCursorToOutput(WOutput *output) {
    if (!output || !m_cursor) {
        return;
    }
    if (!output->cursorList().contains(m_cursor)) {
        output->addCursor(m_cursor);
    }
    if (m_cursor->handle() && output->handle() && m_seat) {
        for (WInputDevice *device : m_seat->deviceList()) {
            if (device && device->type() == WInputDevice::Type::Pointer && device->handle()) {
                wlr_cursor_map_input_to_output(m_cursor->handle(),
                                               device->handle(),
                                               output->handle());
            }
        }
    }
}

void WaylibCompositorAdapter::onInputRemoved(WInputDevice *device) {
    if (device && m_attachedInputDevices.removeAll(device) > 0) {
        Q_EMIT inputDevicesChanged();
    }
    if (m_seat && device) {
        m_seat->detachInputDevice(device);
    }
}

QString WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::CursorShape shape) {
    switch (shape) {
    case Qt::PointingHandCursor:
        return QStringLiteral("pointer");
    case Qt::OpenHandCursor:
        return QStringLiteral("grab");
    case Qt::ClosedHandCursor:
        return QStringLiteral("grabbing");
    case Qt::SizeHorCursor:
    case Qt::SplitHCursor:
        return QStringLiteral("resize-ew");
    case Qt::SizeVerCursor:
    case Qt::SplitVCursor:
        return QStringLiteral("resize-ns");
    case Qt::SizeFDiagCursor:
        return QStringLiteral("resize-nwse");
    case Qt::SizeBDiagCursor:
        return QStringLiteral("resize-nesw");
    case Qt::IBeamCursor:
        return QStringLiteral("text");
    case Qt::BusyCursor:
    case Qt::WaitCursor:
        return QStringLiteral("busy");
    case Qt::ForbiddenCursor:
        return QStringLiteral("not-allowed");
    case Qt::ArrowCursor:
    default:
        return QStringLiteral("default");
    }
}

QString WaylibCompositorAdapter::cursorShapeKeyForWaylibShape(WGlobal::CursorShape shape) {
    using CS = WGlobal::CursorShape;
    switch (shape) {
    case CS::Pointer:
    case CS::Hand1:
    case CS::Alias:
    case CS::Copy:
    case CS::ContextMenu:
        return QStringLiteral("pointer");
    case CS::Grab:
    case CS::AllScroll:
        return QStringLiteral("grab");
    case CS::Grabbing:
    case CS::Move:
    case CS::DndAsk:
        return QStringLiteral("grabbing");
    case CS::EWResize:
    case CS::WResize:
    case CS::EResize:
    case CS::LeftSide:
    case CS::RightSide:
    case CS::ColResize:
        return QStringLiteral("resize-ew");
    case CS::NSResize:
    case CS::NResize:
    case CS::SResize:
    case CS::TopSide:
    case CS::BottomSide:
    case CS::RowResize:
        return QStringLiteral("resize-ns");
    case CS::NWSEResize:
    case CS::NWResize:
    case CS::SEResize:
    case CS::TopLeftCorner:
    case CS::BottomRightCorner:
        return QStringLiteral("resize-nwse");
    case CS::NESWResize:
    case CS::NEResize:
    case CS::SWResize:
    case CS::TopRightCorner:
    case CS::BottomLeftCorner:
        return QStringLiteral("resize-nesw");
    case CS::Text:
    case CS::Xterm:
    case CS::VerticalText:
        return QStringLiteral("text");
    case CS::Watch:
    case CS::Wait:
    case CS::Progress:
        return QStringLiteral("busy");
    case CS::NotAllowed:
    case CS::NoDrop:
        return QStringLiteral("not-allowed");
    case CS::Default:
    case CS::Invalid:
    default:
        return QStringLiteral("default");
    }
}

void WaylibCompositorAdapter::setCompositorCursorOverride(const QString &overrideKey) {
    if (m_compositorCursorOverride == overrideKey) {
        return;
    }
    m_compositorCursorOverride = overrideKey;
    Q_EMIT compositorCursorOverrideChanged();
    updateCursorShapeKey();
}

void WaylibCompositorAdapter::setHoveredCursorKey(const QString &hoveredKey) {
    if (m_hoveredCursorKey == hoveredKey) {
        return;
    }
    m_hoveredCursorKey = hoveredKey;
    Q_EMIT hoveredCursorKeyChanged();
    updateCursorShapeKey();
}

QString WaylibCompositorAdapter::resolveCursorShapeKey() const {
    if (!m_compositorCursorOverride.isEmpty()) {
        return m_compositorCursorOverride;
    }
    if (!m_hoveredCursorKey.isEmpty()) {
        return m_hoveredCursorKey;
    }
    if (m_cursor) {
        const Qt::CursorShape qtShape = m_cursor->cursor().shape();
        if (qtShape != Qt::ArrowCursor && qtShape != Qt::CustomCursor) {
            return cursorShapeKeyForQtShape(qtShape);
        }
        if (m_seat && m_seat->handle() && m_seat->pointerFocusSurface() != nullptr) {
            const WGlobal::CursorShape reqShape = m_cursor->requestedCursorShape();
            if (reqShape != WGlobal::CursorShape::Default && reqShape != WGlobal::CursorShape::Invalid) {
                return cursorShapeKeyForWaylibShape(reqShape);
            }
        }
    }
    return QStringLiteral("default");
}

void WaylibCompositorAdapter::updateCursorShapeKey() {
    const QString nextKey = resolveCursorShapeKey();
    if (m_cursorShapeKey == nextKey) {
        return;
    }
    m_cursorShapeKey = nextKey;
    Q_EMIT cursorVisualChanged();
}

void WaylibCompositorAdapter::bindProcessLauncher(ProcessLauncherService *launcher, bool isolatedNestedSession) {
    if (!launcher) {
        return;
    }
    launcher->setIsolatedNestedSession(isolatedNestedSession);
    if (!m_socketName.isEmpty()) {
        launcher->setWaylandDisplay(m_socketName);
    }
    if (!m_xwaylandDisplayName.isEmpty()) {
        launcher->setXwaylandDisplay(m_xwaylandDisplayName);
    }
    const QPointer<ProcessLauncherService> safeLauncher(launcher);
    connect(this, &WaylibCompositorAdapter::socketNameChanged,
            launcher, [this, safeLauncher]() {
        if (safeLauncher && !m_socketName.isEmpty()) {
            safeLauncher->setWaylandDisplay(m_socketName);
        }
    });
    connect(this, &WaylibCompositorAdapter::xwaylandDisplayNameChanged,
            launcher, [this, safeLauncher]() {
        if (safeLauncher) {
            safeLauncher->setXwaylandDisplay(m_xwaylandDisplayName);
        }
    });
}

} // namespace Systalia::Compositor::WaylibBackend
