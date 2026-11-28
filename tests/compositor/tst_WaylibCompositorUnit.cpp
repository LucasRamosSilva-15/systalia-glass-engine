#include <QtTest>

#include "compositor/waylib/WaylibCompositorAdapter.hpp"
#include "compositor/waylib/WaylibSurfaceAdapter.hpp"
#include "compositor/waylib/WaylibWindowController.hpp"
#include "services/applications/ProcessLauncherService.hpp"
#include "services/input/InputDeviceManager.hpp"
#include "services/session/LogindSessionService.hpp"

#include <woutputrenderwindow.h>
#include <wserver.h>

#include <QGuiApplication>
#include <QQmlEngine>

using namespace Systalia::Compositor::WaylibBackend;
WAYLIB_SERVER_USE_NAMESPACE

class tst_WaylibCompositorUnit final : public QObject {
    Q_OBJECT

private slots:
    void initializationFailsGracefullyOnInvalidState();
    void windowController8WayResizeAndBounds();
    void cursor11StatesMappingAndPrecedence();
    void internalWindowStateAndProcessLauncherBinding();
    void backendModeResolutionDrmGuardAndInputManager();
};

void tst_WaylibCompositorUnit::initializationFailsGracefullyOnInvalidState() {
    WaylibCompositorAdapter adapter;
    QVERIFY(!adapter.isRunning());
    QVERIFY(!adapter.initialize(nullptr, nullptr, WaylibCompositorAdapter::BackendMode::Headless));
    QVERIFY(!adapter.lastError().isEmpty());

    const QByteArray prevDisplay = qgetenv("WAYLAND_DISPLAY");
    qunsetenv("WAYLAND_DISPLAY");
    QQmlEngine dummyEngine;
    WOutputRenderWindow dummyWindow;
    QVERIFY(!adapter.initialize(&dummyWindow, &dummyEngine, WaylibCompositorAdapter::BackendMode::NestedWayland));
    QVERIFY(!adapter.lastError().isEmpty());
    if (!prevDisplay.isEmpty()) {
        qputenv("WAYLAND_DISPLAY", prevDisplay);
    }

    // shutdown() idempotente mesmo sem inicialização bem-sucedida
    adapter.shutdown();
    adapter.shutdown();
    QVERIFY(!adapter.isRunning());
}

void tst_WaylibCompositorUnit::windowController8WayResizeAndBounds() {
    WaylibWindowController ctrl;
    QVERIFY(!ctrl.isResizing());
    QCOMPARE(ctrl.cursorKeyForEdges(Qt::TopEdge | Qt::LeftEdge), QStringLiteral("resize-nwse"));
    QCOMPARE(ctrl.cursorKeyForEdges(Qt::TopEdge | Qt::RightEdge), QStringLiteral("resize-nesw"));
    QCOMPARE(ctrl.cursorKeyForEdges(Qt::BottomEdge | Qt::LeftEdge), QStringLiteral("resize-nesw"));
    QCOMPARE(ctrl.cursorKeyForEdges(Qt::BottomEdge | Qt::RightEdge), QStringLiteral("resize-nwse"));
    QCOMPARE(ctrl.cursorKeyForEdges(Qt::LeftEdge), QStringLiteral("resize-ew"));
    QCOMPARE(ctrl.cursorKeyForEdges(Qt::RightEdge), QStringLiteral("resize-ew"));
    QCOMPARE(ctrl.cursorKeyForEdges(Qt::TopEdge), QStringLiteral("resize-ns"));
    QCOMPARE(ctrl.cursorKeyForEdges(Qt::BottomEdge), QStringLiteral("resize-ns"));

    // Resize Left + Top ancorando fixedRight/fixedBottom e respeitando minimumSize (240x160 cliente)
    ctrl.beginResize(Qt::LeftEdge | Qt::TopEdge, QPointF(100, 100), QRectF(100, 100, 500, 400), 8, 50);
    QVERIFY(ctrl.isResizing());
    const QRectF resized = ctrl.updateResize(QPointF(150, 140), QSizeF(240, 160), QSizeF(0, 0), 8, 50);
    QCOMPARE(resized.x() + resized.width(), 600.0);
    QCOMPARE(resized.y() + resized.height(), 500.0);
    QCOMPARE(resized.width(), 450.0);
    QCOMPARE(resized.height(), 360.0);

    const QRectF clampedMin = ctrl.updateResize(QPointF(580, 480), QSizeF(240, 160), QSizeF(0, 0), 8, 50);
    QCOMPARE(clampedMin.width(), 256.0);
    QCOMPARE(clampedMin.height(), 226.0);
    ctrl.finishResize();
    QVERIFY(!ctrl.isResizing());

    // Resize Right + Bottom respeitando maximumSize
    ctrl.beginResize(Qt::RightEdge | Qt::BottomEdge, QPointF(400, 300), QRectF(100, 100, 300, 200), 8, 50);
    const QRectF clampedMax = ctrl.updateResize(QPointF(900, 900), QSizeF(240, 160), QSizeF(500, 400), 8, 50);
    QCOMPARE(clampedMax.width(), 516.0);
    QCOMPARE(clampedMax.height(), 466.0);
    ctrl.finishResize();

    // Maximização e clamping flutuante sob TopBar/Dock
    QCOMPARE(ctrl.maximizedBounds(1280, 760), QRectF(8, 60, 1264, 692));
    const QPointF underChrome = ctrl.clampFloatingPosition(
        QPointF(-20, -40), QSizeF(480, 340), QSizeF(1280, 760), QPointF(8, 60), 50);
    QCOMPARE(underChrome, QPointF(-20.0, -40.0));
}

void tst_WaylibCompositorUnit::cursor11StatesMappingAndPrecedence() {
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::ArrowCursor), QStringLiteral("default"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::PointingHandCursor), QStringLiteral("pointer"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::OpenHandCursor), QStringLiteral("grab"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::ClosedHandCursor), QStringLiteral("grabbing"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::SizeHorCursor), QStringLiteral("resize-ew"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::SizeVerCursor), QStringLiteral("resize-ns"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::SizeFDiagCursor), QStringLiteral("resize-nwse"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::SizeBDiagCursor), QStringLiteral("resize-nesw"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::IBeamCursor), QStringLiteral("text"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::BusyCursor), QStringLiteral("busy"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForQtShape(Qt::ForbiddenCursor), QStringLiteral("not-allowed"));

    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForWaylibShape(WGlobal::CursorShape::Pointer), QStringLiteral("pointer"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForWaylibShape(WGlobal::CursorShape::EWResize), QStringLiteral("resize-ew"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForWaylibShape(WGlobal::CursorShape::NSResize), QStringLiteral("resize-ns"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForWaylibShape(WGlobal::CursorShape::NWSEResize), QStringLiteral("resize-nwse"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForWaylibShape(WGlobal::CursorShape::NESWResize), QStringLiteral("resize-nesw"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForWaylibShape(WGlobal::CursorShape::Text), QStringLiteral("text"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForWaylibShape(WGlobal::CursorShape::Wait), QStringLiteral("busy"));
    QCOMPARE(WaylibCompositorAdapter::cursorShapeKeyForWaylibShape(WGlobal::CursorShape::NotAllowed), QStringLiteral("not-allowed"));

    WaylibCompositorAdapter adapter;
    QCOMPARE(adapter.cursorShapeKey(), QStringLiteral("default"));
    adapter.setHoveredCursorKey(QStringLiteral("resize-nesw"));
    QCOMPARE(adapter.cursorShapeKey(), QStringLiteral("resize-nesw"));
    adapter.setCompositorCursorOverride(QStringLiteral("grabbing"));
    QCOMPARE(adapter.cursorShapeKey(), QStringLiteral("grabbing"));
    adapter.setCompositorCursorOverride(QString());
    QCOMPARE(adapter.cursorShapeKey(), QStringLiteral("resize-nesw"));
    adapter.setHoveredCursorKey(QString());
    QCOMPARE(adapter.cursorShapeKey(), QStringLiteral("default"));
}

void tst_WaylibCompositorUnit::internalWindowStateAndProcessLauncherBinding() {
    WaylibSurfaceAdapter surfaceAdapter;
    surfaceAdapter.initializeInternalWindows(1280, 1264, 592);
    QVERIFY(!surfaceAdapter.hasMaximizedWindowInActiveWorkspace());
    surfaceAdapter.raiseInternalWindow(QStringLiteral("files"));
    QVERIFY(surfaceAdapter.filesWindowOpen());
    QCOMPARE(surfaceAdapter.filesWindowZOrder(), 32);
    surfaceAdapter.toggleInternalWindowMaximized(QStringLiteral("files"), 1280, 760);
    QVERIFY(surfaceAdapter.filesWindowMaximized());
    QVERIFY(surfaceAdapter.hasMaximizedWindowInActiveWorkspace());
    QCOMPARE(surfaceAdapter.filesWindowGeometry(), QRectF(8, 60, 1264, 692));
    surfaceAdapter.toggleInternalWindowMaximized(QStringLiteral("files"), 1280, 760);
    QVERIFY(!surfaceAdapter.filesWindowMaximized());
    QVERIFY(!surfaceAdapter.hasMaximizedWindowInActiveWorkspace());
    surfaceAdapter.closeInternalWindow(QStringLiteral("files"));
    QVERIFY(!surfaceAdapter.filesWindowOpen());

    // Propagação C++ direta de socketName / xwaylandDisplay / isolatedNestedSession para ProcessLauncherService
    ProcessLauncherService launcher;
    WaylibCompositorAdapter adapter;
    adapter.bindProcessLauncher(&launcher, true);
    QVERIFY(launcher.isolatedNestedSession());
    QCOMPARE(launcher.waylandDisplay(), QStringLiteral("wayland-systalia-0"));
    QCOMPARE(launcher.xwaylandDisplay(), adapter.xwaylandDisplayName());

    const QProcessEnvironment nestedEnv = ProcessLauncherService::waylandProcessEnvironment(
        QStringLiteral("sge-test-socket"), true);
    QVERIFY(!nestedEnv.contains(QStringLiteral("DISPLAY")));
    QCOMPARE(nestedEnv.value(QStringLiteral("ELECTRON_OZONE_PLATFORM_HINT")), QStringLiteral("wayland"));

    const QProcessEnvironment x11Env = ProcessLauncherService::waylandProcessEnvironment(
        QStringLiteral("sge-test-socket"), true, QStringLiteral(":42"));
    QCOMPARE(x11Env.value(QStringLiteral("DISPLAY")), QStringLiteral(":42"));
    QCOMPARE(x11Env.value(QStringLiteral("WAYLAND_DISPLAY")), QStringLiteral("sge-test-socket"));

    const QStringList codeArgs = ProcessLauncherService::effectiveArgumentsForLaunch(
        QStringLiteral("code"), {}, QStringLiteral("sge-test-socket"), true);
    QVERIFY(std::any_of(codeArgs.cbegin(), codeArgs.cend(), [](const QString &arg) {
        return arg.startsWith(QStringLiteral("--user-data-dir="));
    }));
    QVERIFY(codeArgs.contains(QStringLiteral("--new-window")));
    QVERIFY(codeArgs.contains(QStringLiteral("--ozone-platform=wayland")));
}

void tst_WaylibCompositorUnit::backendModeResolutionDrmGuardAndInputManager() {
    using BM = WaylibCompositorAdapter::BackendMode;
    QCOMPARE(WaylibCompositorAdapter::resolveEffectiveBackendMode(
                 BM::Auto, QByteArrayLiteral("wayland-0"), QByteArray()),
             BM::NestedWayland);
    QCOMPARE(WaylibCompositorAdapter::resolveEffectiveBackendMode(
                 BM::Auto, QByteArray(), QByteArrayLiteral(":0")),
             BM::NestedWayland);
    QCOMPARE(WaylibCompositorAdapter::resolveEffectiveBackendMode(
                 BM::Auto, QByteArray(), QByteArray()),
             BM::DrmKms);
    QCOMPARE(WaylibCompositorAdapter::resolveEffectiveBackendMode(
                 BM::Headless, QByteArrayLiteral("wayland-0"), QByteArrayLiteral(":0")),
             BM::Headless);

    // Trava de segurança DRM/KMS: rejeita sessão gráfica ativa e rejeita logind sem controle
    const auto blockedGraphical = WaylibCompositorAdapter::evaluateDrmPreconditions(
        QByteArrayLiteral("wayland-0"), QByteArray(), true, true, true);
    QVERIFY(!blockedGraphical.allowed);
    QVERIFY(!blockedGraphical.reason.isEmpty());

    const auto blockedNoControl = WaylibCompositorAdapter::evaluateDrmPreconditions(
        QByteArray(), QByteArray(), false, true, false);
    QVERIFY(!blockedNoControl.allowed);
    QVERIFY(!blockedNoControl.reason.isEmpty());

    const auto allowedTty = WaylibCompositorAdapter::evaluateDrmPreconditions(
        QByteArray(), QByteArray(), false, true, true);
    QVERIFY(allowedTty.allowed);
    QVERIFY(allowedTty.reason.isEmpty());

    // Tentativa de initialize(..., DrmKms) em ambiente de teste sem controle DRM falha com segurança
    WaylibCompositorAdapter adapter;
    QQmlEngine dummyEngine;
    WOutputRenderWindow dummyWindow;
    LogindSessionService logind;
    adapter.attachLogindSessionService(&logind);
    QVERIFY(!adapter.initialize(&dummyWindow, &dummyEngine, BM::DrmKms));
    QVERIFY(!adapter.lastError().isEmpty());
    QVERIFY(!adapter.isRunning());

    // WaylibOutputAdapter inicial e vínculo limpo com InputDeviceManager
    QCOMPARE(adapter.outputAdapter()->outputCount(), 0);
    QVERIFY(adapter.outputAdapter()->outputsSnapshot().isEmpty());

    InputDeviceManager inputMgr;
    adapter.attachInputDeviceManager(&inputMgr);
    QCOMPARE(adapter.inputDeviceManager(), &inputMgr);
    QCOMPARE(adapter.attachedInputDeviceCount(), 0);
}

int main(int argc, char *argv[]) {
    WServer::initializeQPA();
    QGuiApplication::setAttribute(Qt::AA_UseOpenGLES);
    QGuiApplication app(argc, argv);
    tst_WaylibCompositorUnit tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_WaylibCompositorUnit.moc"
