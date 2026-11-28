#pragma once

#include "compositor/waylib/WaylibCompositorAdapter.hpp"
#include "services/applications/AppRegistryService.hpp"
#include "services/applications/ProcessLauncherService.hpp"
#include "services/windows/WorkspaceManagerService.hpp"

#include <woutputrenderwindow.h>
#include <wserver.h>
#include <wtoplevelsurface.h>
#include <wxdgpopupsurfaceitem.h>
#include <wxdgtoplevelsurfaceitem.h>
#include <wxwaylandsurfaceitem.h>

#include <QCoreApplication>
#include <QFile>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlProperty>
#include <QQuickItem>
#include <QTemporaryDir>
#include <QTimer>

#include <memory>

void qml_register_types_Systalia_Engine();

namespace Systalia::Tests {

WAYLIB_SERVER_USE_NAMESPACE
using namespace Systalia::Compositor::WaylibBackend;

template <typename Pred>
inline bool waitUntil(Pred &&pred, int timeoutMs) {
    if (pred()) {
        return true;
    }
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    QTimer pollTimer;
    pollTimer.setInterval(10);
    QObject::connect(&pollTimer, &QTimer::timeout, &loop, [&]() {
        if (pred()) {
            loop.quit();
        }
    });
    timeout.start(timeoutMs);
    pollTimer.start();
    loop.exec();
    return pred();
}

inline WSurfaceItem *findToplevelItemInLayer(QQuickItem *clientLayer, WToplevelSurface *target) {
    if (!clientLayer || !target) {
        return nullptr;
    }
    for (QQuickItem *delegateRoot : clientLayer->childItems()) {
        for (QQuickItem *child : delegateRoot->findChildren<QQuickItem *>()) {
            if (auto *item = qobject_cast<WXdgToplevelSurfaceItem *>(child)) {
                if (item->shellSurface() == target) {
                    return item;
                }
            }
            if (auto *item = qobject_cast<WXWaylandSurfaceItem *>(child)) {
                if (item->shellSurface() == target) {
                    return item;
                }
            }
        }
    }
    return nullptr;
}

inline QQuickItem *findFrameForToplevelItem(QQuickItem *item) {
    for (QQuickItem *p = item ? item->parentItem() : nullptr; p; p = p->parentItem()) {
        if (p->property("windowShellSurface").isValid()) {
            return p;
        }
    }
    return nullptr;
}

inline WXWaylandSurfaceItem *findXWaylandOverlayItemInLayer(QQuickItem *overlayLayer) {
    if (!overlayLayer) {
        return nullptr;
    }
    for (QQuickItem *delegateRoot : overlayLayer->childItems()) {
        if (auto *direct = qobject_cast<WXWaylandSurfaceItem *>(delegateRoot)) {
            return direct;
        }
        for (QQuickItem *child : delegateRoot->findChildren<QQuickItem *>()) {
            if (auto *item = qobject_cast<WXWaylandSurfaceItem *>(child)) {
                return item;
            }
        }
    }
    return nullptr;
}

inline WXdgPopupSurfaceItem *findPopupItemInLayer(QQuickItem *popupLayer) {
    if (!popupLayer) {
        return nullptr;
    }
    for (QQuickItem *delegateRoot : popupLayer->childItems()) {
        if (auto *direct = qobject_cast<WXdgPopupSurfaceItem *>(delegateRoot)) {
            return direct;
        }
        for (QQuickItem *child : delegateRoot->findChildren<QQuickItem *>()) {
            if (auto *item = qobject_cast<WXdgPopupSurfaceItem *>(child)) {
                return item;
            }
        }
    }
    return nullptr;
}

inline QQuickItem *findVisualChildByObjectName(QQuickItem *root, const QString &name) {
    if (!root) {
        return nullptr;
    }
    if (root->objectName() == name) {
        return root;
    }
    for (QQuickItem *child : root->childItems()) {
        if (QQuickItem *found = findVisualChildByObjectName(child, name)) {
            return found;
        }
    }
    return nullptr;
}

inline int countVisualChildrenByObjectName(QQuickItem *root, const QString &name) {
    if (!root) {
        return 0;
    }
    int count = (root->objectName() == name) ? 1 : 0;
    for (QQuickItem *child : root->childItems()) {
        count += countVisualChildrenByObjectName(child, name);
    }
    return count;
}

class WaylibTestSession final {
public:
    WaylibTestSession()
        : m_runtimeDir(QStringLiteral("/tmp/sge-waylib-test-XXXXXX"))
        , m_hadOriginalRuntimeDir(qEnvironmentVariableIsSet("XDG_RUNTIME_DIR"))
        , m_originalRuntimeDir(qgetenv("XDG_RUNTIME_DIR")) {
        if (m_runtimeDir.isValid()) {
            qputenv("XDG_RUNTIME_DIR", m_runtimeDir.path().toUtf8());
        }
    }

    ~WaylibTestSession() {
        shutdown();
        if (m_hadOriginalRuntimeDir) {
            qputenv("XDG_RUNTIME_DIR", m_originalRuntimeDir);
        } else {
            qunsetenv("XDG_RUNTIME_DIR");
        }
    }

    WaylibTestSession(const WaylibTestSession &) = delete;
    WaylibTestSession &operator=(const WaylibTestSession &) = delete;

    bool startHeadless(const QString &socketPrefix, QString *errorOut = nullptr) {
        if (m_adapter && m_adapter->isRunning() && m_rootObj && m_renderWindow) {
            if (auto *wsMgr = WorkspaceManagerService::instance()) {
                wsMgr->switchToWorkspace(0);
            }
            return true;
        }
        shutdown();

        qml_register_types_Systalia_Engine();
        WaylibCompositorAdapter::registerQmlTypes();

        m_engine = std::make_unique<QQmlApplicationEngine>();
        m_engine->addImportPath(QStringLiteral(SGE_WAYLIB_QML_IMPORT_PATH));
        m_engine->addImageProvider(QStringLiteral("desktopIcons"), new DesktopIconProvider());

        m_adapter = std::make_unique<WaylibCompositorAdapter>();
        QQmlComponent component(
            m_engine.get(),
            QUrl(QStringLiteral("qrc:/qt/qml/Systalia/Engine/src/qml/waylib/WaylibNestedShell.qml")));
        if (component.isError()) {
            if (errorOut) {
                *errorOut = component.errorString();
            }
            return false;
        }
        m_rootObj.reset(component.createWithInitialProperties(
            {{QStringLiteral("compositorAdapter"), QVariant::fromValue(m_adapter.get())}}));
        if (!m_rootObj) {
            if (errorOut) {
                *errorOut = component.errorString();
            }
            return false;
        }
        m_renderWindow = qobject_cast<WOutputRenderWindow *>(
            QQmlProperty::read(m_rootObj.get(), QStringLiteral("renderWindow")).value<QObject *>());
        if (!m_renderWindow) {
            if (errorOut) {
                *errorOut = QStringLiteral("renderWindow não encontrada em WaylibNestedShell.qml");
            }
            return false;
        }

        const QString customSocket = QStringLiteral("%1-%2")
                                         .arg(socketPrefix)
                                         .arg(QCoreApplication::applicationPid());
        if (auto *launcher = m_engine->singletonInstance<ProcessLauncherService *>(
                QStringLiteral("Systalia.System"), QStringLiteral("ProcessLauncher"))) {
            m_adapter->bindProcessLauncher(launcher, true);
        }
        if (!m_adapter->initialize(m_renderWindow, m_engine.get(),
                                   WaylibCompositorAdapter::BackendMode::Headless, customSocket)) {
            if (errorOut) {
                *errorOut = m_adapter->lastError();
            }
            return false;
        }
        return true;
    }

    QProcess *spawnTestClient(const QString &title,
                              const QString &appId,
                              int lifeMs = 0,
                              bool popup = false,
                              bool xcb = false) {
        const QString clientBin = QCoreApplication::applicationDirPath()
                                  + QStringLiteral("/tst_waylib_test_client");
        if (!QFile::exists(clientBin)) {
            return nullptr;
        }
        auto *proc = new QProcess();
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        if (xcb) {
            env.remove(QStringLiteral("WAYLAND_DISPLAY"));
            env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("xcb"));
            env.insert(QStringLiteral("DISPLAY"), m_adapter ? m_adapter->xwaylandDisplayName() : QString());
        } else {
            env.remove(QStringLiteral("DISPLAY"));
            env.insert(QStringLiteral("QT_QPA_PLATFORM"), QStringLiteral("wayland"));
            env.insert(QStringLiteral("WAYLAND_DISPLAY"), m_adapter ? m_adapter->socketName() : QString());
        }
        env.insert(QStringLiteral("SGE_TEST_CLIENT_TITLE"), title);
        env.insert(QStringLiteral("SGE_TEST_CLIENT_APP_ID"), appId);
        env.insert(QStringLiteral("SGE_TEST_CLIENT_MS"), QString::number(lifeMs));
        if (popup) {
            env.insert(QStringLiteral("SGE_TEST_CLIENT_POPUP"), QStringLiteral("1"));
        }
        proc->setProcessEnvironment(env);
        if (xcb) {
            proc->start(clientBin, {QStringLiteral("-platform"), QStringLiteral("xcb")});
        } else {
            proc->start(clientBin);
        }
        m_children.append(proc);
        return proc;
    }

    static bool hasOrphanXwayland() {
        QProcess pgrep;
        pgrep.start(QStringLiteral("pgrep"),
                    {QStringLiteral("-P"),
                     QString::number(QCoreApplication::applicationPid()),
                     QStringLiteral("Xwayland")});
        pgrep.waitForFinished(2000);
        return pgrep.exitCode() == 0;
    }

    void cleanupChildren() {
        for (QProcess *proc : m_children) {
            if (!proc) {
                continue;
            }
            if (proc->state() != QProcess::NotRunning) {
                proc->terminate();
                if (!proc->waitForFinished(2000)) {
                    proc->kill();
                    proc->waitForFinished(1000);
                }
            }
            delete proc;
        }
        m_children.clear();
    }

    void resetRootObject() {
        m_rootObj.reset();
        m_renderWindow = nullptr;
    }

    void shutdown() {
        cleanupChildren();
        m_rootObj.reset();
        if (m_adapter) {
            m_adapter->shutdown();
            m_adapter.reset();
        }
        m_renderWindow = nullptr;
        m_engine.reset();
        QCoreApplication::processEvents();
    }

    QQmlApplicationEngine *engine() const noexcept { return m_engine.get(); }
    WaylibCompositorAdapter *adapter() const noexcept { return m_adapter.get(); }
    QObject *rootObject() const noexcept { return m_rootObj.get(); }
    WOutputRenderWindow *renderWindow() const noexcept { return m_renderWindow; }

private:
    QTemporaryDir m_runtimeDir;
    bool m_hadOriginalRuntimeDir = false;
    QByteArray m_originalRuntimeDir;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
    std::unique_ptr<WaylibCompositorAdapter> m_adapter;
    std::unique_ptr<QObject> m_rootObj;
    WOutputRenderWindow *m_renderWindow = nullptr;
    QList<QProcess *> m_children;
};

} // namespace Systalia::Tests
