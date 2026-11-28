#include <QtTest>

#include "WaylibTestHarness.hpp"

#include <wxwayland.h>
#include <wxwaylandsurface.h>
#include <wxwaylandsurfaceitem.h>

#include <QAbstractListModel>
#include <QPointer>
#include <QSignalSpy>

using namespace Systalia::Tests;

class tst_WaylibXWaylandE2E final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void xwaylandIsolatedLifecycleAndOverrideRedirect();

private:
    WaylibTestSession m_session;
};

void tst_WaylibXWaylandE2E::initTestCase() {
    if (!QFile::exists(QStringLiteral("/usr/bin/Xwayland"))) {
        QSKIP("/usr/bin/Xwayland não está instalado neste ambiente");
    }
    QString err;
    QVERIFY2(m_session.startHeadless(QStringLiteral("systalia-waylib-xw-e2e"), &err), qPrintable(err));
    QTRY_VERIFY(m_session.adapter()->outputAdapter()->outputCount() >= 1);
}

void tst_WaylibXWaylandE2E::cleanupTestCase() {
    m_session.shutdown();
    QVERIFY2(!WaylibTestSession::hasOrphanXwayland(), "Processo Xwayland órfão detectado após cleanupTestCase()");
}

void tst_WaylibXWaylandE2E::xwaylandIsolatedLifecycleAndOverrideRedirect() {
    WaylibCompositorAdapter *adapter = m_session.adapter();
    WaylibSurfaceAdapter *surfaceAdapter = adapter->surfaceAdapter();
    WOutputRenderWindow *renderWindow = m_session.renderWindow();
    QQmlApplicationEngine *engine = m_session.engine();
    QVERIFY(adapter != nullptr && surfaceAdapter != nullptr && renderWindow != nullptr && engine != nullptr);

    QTRY_VERIFY_WITH_TIMEOUT(adapter->xwaylandEnabled(), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(!adapter->xwaylandDisplayName().isEmpty(), 5000);
    const QString xwaylandDisplay = adapter->xwaylandDisplayName();
    const QString hostDisplay = qEnvironmentVariable("DISPLAY");
    if (!hostDisplay.isEmpty()) {
        QVERIFY2(xwaylandDisplay != hostDisplay,
                 qPrintable(QStringLiteral("XWayland isolado não pode colidir com DISPLAY do host (%1)")
                                .arg(hostDisplay)));
    }

    auto *launcher = engine->singletonInstance<ProcessLauncherService *>(
        QStringLiteral("Systalia.System"), QStringLiteral("ProcessLauncher"));
    QVERIFY(launcher != nullptr);
    QTRY_COMPARE(launcher->waylandDisplay(), adapter->socketName());
    QTRY_COMPARE(launcher->xwaylandDisplay(), xwaylandDisplay);
    QVERIFY(launcher->isolatedNestedSession());

    const QProcessEnvironment x11Env = ProcessLauncherService::waylandProcessEnvironment(
        adapter->socketName(), true, xwaylandDisplay);
    QCOMPARE(x11Env.value(QStringLiteral("DISPLAY")), xwaylandDisplay);
    QCOMPARE(x11Env.value(QStringLiteral("WAYLAND_DISPLAY")), adapter->socketName());

    auto *clientLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibClientLayer"));
    auto *overlayLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibXWaylandOverlayLayer"));
    auto *dockV2 = renderWindow->findChild<QQuickItem *>(QStringLiteral("valoDockV2"));
    QVERIFY(clientLayer != nullptr && overlayLayer != nullptr && dockV2 != nullptr);
    QVERIFY(surfaceAdapter->xwaylandOverlayModel() != nullptr);

    QProcess *x11Client = m_session.spawnTestClient(
        QStringLiteral("XWayland Client Alpha"), QStringLiteral("sge-xwayland-client"), 15000, true, true);
    QVERIFY(x11Client != nullptr);
    QVERIFY2(x11Client->waitForStarted(3000), qPrintable(x11Client->errorString()));

    QVERIFY(waitUntil([&]() {
        for (QObject *obj : surfaceAdapter->surfaces()) {
            if (auto *xw = qobject_cast<WXWaylandSurface *>(obj)) {
                if (xw->title() == QStringLiteral("XWayland Client Alpha") && xw->surface() != nullptr) {
                    return true;
                }
            }
        }
        return false;
    }, 6000));

    WXWaylandSurface *xwSurf = nullptr;
    int xwRow = -1;
    const auto allSurfaces = surfaceAdapter->surfaces();
    for (int i = 0; i < allSurfaces.size(); ++i) {
        if (auto *xw = qobject_cast<WXWaylandSurface *>(allSurfaces.at(i))) {
            if (xw->title() == QStringLiteral("XWayland Client Alpha")) {
                xwSurf = xw;
                xwRow = i;
                break;
            }
        }
    }
    WToplevelSurface *surf = xwSurf;
    QVERIFY2(xwSurf != nullptr, "Superfície X11 deveria ser WXWaylandSurface");
    QVERIFY(!xwSurf->isBypassManager());

    QAbstractListModel *winModel = surfaceAdapter->windowModel();
    QVERIFY(winModel != nullptr);
    QVERIFY(winModel->rowCount() >= 1);
    const int initialWinRows = winModel->rowCount();
    const int isXWaylandRole = winModel->roleNames().key(QByteArrayLiteral("isXWayland"), -1);
    QVERIFY(isXWaylandRole >= 0);
    QCOMPARE(winModel->data(winModel->index(xwRow, 0), isXWaylandRole).toBool(), true);

    QVERIFY(waitUntil([&]() {
        return qobject_cast<WXWaylandSurfaceItem *>(findToplevelItemInLayer(clientLayer, surf)) != nullptr;
    }, 5000));

    // Override-redirect (Qt::ToolTip 140x90) deve ir para xwaylandOverlayModel, sem poluir windowModel
    QAbstractListModel *overlayModel = surfaceAdapter->xwaylandOverlayModel();
    const int overlayWidthRole = overlayModel->roleNames().key(QByteArrayLiteral("overlayWidth"), -1);
    QVERIFY(overlayWidthRole >= 0);
    auto hasTooltipOverlay = [&]() {
        for (int r = 0; r < overlayModel->rowCount(); ++r) {
            if (overlayModel->data(overlayModel->index(r, 0), overlayWidthRole).toReal() >= 100.0) {
                return true;
            }
        }
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(hasTooltipOverlay(), 5000);
    QCOMPARE(winModel->rowCount(), initialWinRows);
    QTRY_VERIFY_WITH_TIMEOUT(findXWaylandOverlayItemInLayer(overlayLayer) != nullptr, 3000);

    // Ciclo de foco, resize, maximize com auto-hide da Dock e fechamento limpo
    QPointer<WToplevelSurface> safeSurf(surf);
    surfaceAdapter->activateSurface(surf);
    QTRY_COMPARE(surfaceAdapter->activeSurface(), safeSurf.data());
    surfaceAdapter->resizeSurface(surf, 520, 360);
    renderWindow->update();
    QTRY_VERIFY_WITH_TIMEOUT(safeSurf
                                 && (safeSurf->getContentGeometry().width() >= 500
                                     || (safeSurf->surface() && safeSurf->surface()->size().width() >= 500)),
                             5000);
    QVERIFY(dockV2->isVisible());
    surfaceAdapter->toggleMaximize(safeSurf.data());
    QVERIFY(surfaceAdapter->isMaximized(safeSurf.data()));
    QTRY_VERIFY(!dockV2->isVisible());

    surfaceAdapter->requestClose(safeSurf.data());
    QVERIFY(waitUntil([&]() { return x11Client->state() == QProcess::NotRunning; }, 5000));
    QCOMPARE(x11Client->exitStatus(), QProcess::NormalExit);
    QCOMPARE(x11Client->exitCode(), 0);
    QTRY_COMPARE(surfaceAdapter->surfaceCount(), 0);
    QTRY_VERIFY_WITH_TIMEOUT(!hasTooltipOverlay(), 3000);

    m_session.shutdown();
    QVERIFY(!adapter->isRunning());
    QVERIFY2(!WaylibTestSession::hasOrphanXwayland(), "Processo Xwayland órfão detectado após shutdown()");
}

int main(int argc, char *argv[]) {
    WServer::initializeQPA();
    QGuiApplication::setAttribute(Qt::AA_UseOpenGLES);
    QGuiApplication app(argc, argv);
    tst_WaylibXWaylandE2E tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_WaylibXWaylandE2E.moc"
