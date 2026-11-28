#include <QtTest>

#include "WaylibTestHarness.hpp"
#include "services/windows/WorkspaceManagerService.hpp"

#include <wcursor.h>
#include <wseat.h>
#include <wxdgdecorationmanager.h>

#include <QAbstractListModel>
#include <QSignalSpy>

using namespace Systalia::Tests;

class tst_WaylibWaylandE2E final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void waylandProtocolsAndXdgDecorationNegotiation();
    void singleClientPopupAndProcessLauncherE2E();
    void multiClientLifecycleWorkspaceAndIdempotentShutdownE2E();

private:
    WaylibTestSession m_session;
};

void tst_WaylibWaylandE2E::initTestCase() {
    QString err;
    QVERIFY2(m_session.startHeadless(QStringLiteral("systalia-waylib-wl-e2e"), &err), qPrintable(err));
    QTRY_VERIFY(m_session.adapter()->outputAdapter()->outputCount() >= 1);
}

void tst_WaylibWaylandE2E::cleanupTestCase() {
    m_session.shutdown();
}

void tst_WaylibWaylandE2E::waylandProtocolsAndXdgDecorationNegotiation() {
    WaylibCompositorAdapter &adapter = *m_session.adapter();
    QVERIFY(adapter.isRunning());

    auto *decoMgr = adapter.xdgDecorationManager();
    QVERIFY(decoMgr != nullptr);
    QCOMPARE(decoMgr->interfaceName(), QByteArrayView("zxdg_decoration_manager_v1"));
    QCOMPARE(decoMgr->preferredMode(), WXdgDecorationManager::Server);

    QSignalSpy modeSpy(decoMgr, &WXdgDecorationManager::preferredModeChanged);
    decoMgr->setPreferredMode(WXdgDecorationManager::Client);
    QCOMPARE(decoMgr->preferredMode(), WXdgDecorationManager::Client);
    decoMgr->setPreferredMode(WXdgDecorationManager::Server);
    QCOMPARE(decoMgr->preferredMode(), WXdgDecorationManager::Server);
    QCOMPARE(modeSpy.count(), 2);

    QProcess wlInfo;
    QProcessEnvironment infoEnv = QProcessEnvironment::systemEnvironment();
    infoEnv.insert(QStringLiteral("WAYLAND_DISPLAY"), adapter.socketName());
    wlInfo.setProcessEnvironment(infoEnv);
    wlInfo.start(QStringLiteral("wayland-info"));
    QVERIFY2(wlInfo.waitForStarted(2000), qPrintable(wlInfo.errorString()));
    QVERIFY(waitUntil([&]() { return wlInfo.state() == QProcess::NotRunning; }, 4000));
    QCOMPARE(wlInfo.exitStatus(), QProcess::NormalExit);
    QCOMPARE(wlInfo.exitCode(), 0);
    const QByteArray infoOut = wlInfo.readAllStandardOutput();
    for (const char *iface : {
             "wl_compositor",
             "wl_subcompositor",
             "xdg_wm_base",
             "wp_viewporter",
             "wl_data_device_manager",
             "zwp_primary_selection_device_manager_v1",
             "xdg_activation_v1",
             "wp_fractional_scale_manager_v1",
             "wp_cursor_shape_manager_v1",
             "zwp_text_input_manager_v3",
             "zxdg_decoration_manager_v1",
         }) {
        QVERIFY2(infoOut.contains(iface), iface);
    }
}

void tst_WaylibWaylandE2E::singleClientPopupAndProcessLauncherE2E() {
    WaylibCompositorAdapter &adapter = *m_session.adapter();
    WaylibSurfaceAdapter *surfaceAdapter = adapter.surfaceAdapter();
    WOutputRenderWindow *renderWindow = m_session.renderWindow();
    QQmlApplicationEngine &engine = *m_session.engine();
    auto *clientLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibClientLayer"));
    QVERIFY(surfaceAdapter != nullptr && clientLayer != nullptr);

    const QString clientBin = QCoreApplication::applicationDirPath() + QStringLiteral("/tst_waylib_test_client");
    QVERIFY2(QFile::exists(clientBin), qPrintable(clientBin));

    QSignalSpy surfaceAddedSpy(surfaceAdapter, &WaylibSurfaceAdapter::surfaceAdded);
    QSignalSpy surfaceRemovedSpy(surfaceAdapter, &WaylibSurfaceAdapter::surfaceRemoved);

    // Lançamento via ProcessLauncher (propagação C++ de socketName + isolatedNestedSession)
    auto *launcher = engine.singletonInstance<ProcessLauncherService *>(
        QStringLiteral("Systalia.System"), QStringLiteral("ProcessLauncher"));
    QVERIFY(launcher != nullptr);
    QTRY_COMPARE(launcher->waylandDisplay(), adapter.socketName());
    QTRY_VERIFY(launcher->isolatedNestedSession());
    QVERIFY(launcher->launch(clientBin));
    QVERIFY(waitUntil([&]() { return surfaceAddedSpy.count() >= 1; }, 5000));
    QCOMPARE(surfaceAdapter->surfaceCount(), 1);
    QVERIFY(surfaceAdapter->activeSurface() != nullptr);
    QVERIFY(waitUntil([&]() { return surfaceRemovedSpy.count() >= 1; }, 5000));
    QCOMPARE(surfaceAdapter->surfaceCount(), 0);
    surfaceAddedSpy.clear();
    surfaceRemovedSpy.clear();

    // Cliente único com popup XDG + sinais moveRequested / resizeRequested
    QSignalSpy popupAddedSpy(surfaceAdapter, &WaylibSurfaceAdapter::popupAdded);
    QSignalSpy popupRemovedSpy(surfaceAdapter, &WaylibSurfaceAdapter::popupRemoved);

    QProcess *soloClient = m_session.spawnTestClient(
        QStringLiteral("Solo Popup Client"), QStringLiteral("org.systalia.solo"), 1500, true, false);
    QVERIFY(soloClient != nullptr);
    QVERIFY2(soloClient->waitForStarted(3000), qPrintable(soloClient->errorString()));

    QVERIFY(waitUntil([&]() { return surfaceAddedSpy.count() >= 1; }, 5000));
    auto *surf = qobject_cast<WToplevelSurface *>(surfaceAdapter->surfaces().first());
    QVERIFY(surf != nullptr);
    QVERIFY(waitUntil([&]() { return findToplevelItemInLayer(clientLayer, surf) != nullptr; }, 3000));
    QCOMPARE(surfaceAdapter->surfaceCount(), 1);

    QVERIFY(waitUntil([&]() { return popupAddedSpy.count() >= 1; }, 5000));
    QVERIFY(surfaceAdapter->popupCount() >= 1);
    QVERIFY(surfaceAdapter->popupModel() != nullptr);
    auto *popupLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibPopupLayer"));
    QVERIFY(popupLayer != nullptr);
    QVERIFY(waitUntil([&]() { return findPopupItemInLayer(popupLayer) != nullptr; }, 3000));

    QSignalSpy moveReqSpy(surfaceAdapter, &WaylibSurfaceAdapter::moveRequested);
    QSignalSpy resizeReqSpy(surfaceAdapter, &WaylibSurfaceAdapter::resizeRequested);
    Q_EMIT surf->requestMove(adapter.seat(), 1);
    Q_EMIT surf->requestResize(adapter.seat(), Qt::RightEdge | Qt::BottomEdge, 2);
    QCOMPARE(moveReqSpy.count(), 1);
    QCOMPARE(resizeReqSpy.count(), 1);

    QVERIFY(waitUntil([&]() { return surfaceRemovedSpy.count() >= 1; }, 5000));
    QVERIFY(waitUntil([&]() { return popupRemovedSpy.count() >= 1; }, 3000));
    QCOMPARE(surfaceAdapter->popupCount(), 0);
    QVERIFY(soloClient->state() == QProcess::NotRunning || soloClient->waitForFinished(3000));
    QCOMPARE(surfaceAdapter->surfaceCount(), 0);
    QVERIFY(surfaceAdapter->activeSurface() == nullptr);
}

void tst_WaylibWaylandE2E::multiClientLifecycleWorkspaceAndIdempotentShutdownE2E() {
    WaylibCompositorAdapter &adapter = *m_session.adapter();
    WaylibSurfaceAdapter *surfaceAdapter = adapter.surfaceAdapter();
    WOutputRenderWindow *renderWindow = m_session.renderWindow();
    QObject *rootObj = m_session.rootObject();

    auto *contentLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("desktopContentLayer"));
    auto *backdropSource = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibDesktopBackdropSource"));
    auto *topBar = renderWindow->findChild<QQuickItem *>(QStringLiteral("topBar"));
    auto *dockV2 = renderWindow->findChild<QQuickItem *>(QStringLiteral("valoDockV2"));
    auto *clientLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibClientLayer"));
    QVERIFY(contentLayer && backdropSource && topBar && dockV2 && clientLayer);

    QAbstractListModel *model = surfaceAdapter->windowModel();
    QVERIFY(model != nullptr);

    QProcess *clientA = m_session.spawnTestClient(
        QStringLiteral("Window Alpha"), QStringLiteral("org.systalia.alpha"), 0, false, false);
    QVERIFY(clientA != nullptr);
    QVERIFY2(clientA->waitForStarted(3000), qPrintable(clientA->errorString()));
    QVERIFY(waitUntil([&]() {
        return surfaceAdapter->surfaceCount() == 1
               && surfaceAdapter->activeTitle() == QStringLiteral("Window Alpha");
    }, 5000));

    auto *surfA = surfaceAdapter->activeSurface();
    QVERIFY(surfA != nullptr);
    QTRY_COMPARE(rootObj->property("neededClientBackdropStages").toInt(), 0);

    QProcess *clientB = m_session.spawnTestClient(
        QStringLiteral("Window Beta"), QStringLiteral("org.systalia.beta"), 0, false, false);
    QVERIFY(clientB != nullptr);
    QVERIFY2(clientB->waitForStarted(3000), qPrintable(clientB->errorString()));
    QVERIFY(waitUntil([&]() {
        return surfaceAdapter->surfaceCount() == 2
               && surfaceAdapter->activeTitle() == QStringLiteral("Window Beta")
               && surfaceAdapter->activeAppId() == QStringLiteral("org.systalia.beta");
    }, 5000));

    auto *surfB = surfaceAdapter->activeSurface();
    QVERIFY(surfB != nullptr && surfB != surfA);
    QCOMPARE(model->rowCount(), 2);
    QVERIFY(waitUntil([&]() {
        return findToplevelItemInLayer(clientLayer, surfA) != nullptr
               && findToplevelItemInLayer(clientLayer, surfB) != nullptr;
    }, 3000));
    QTRY_COMPARE(rootObj->property("neededClientBackdropStages").toInt(), 1);

    // Z-order, foco e transparência inter-janelas acíclica
    QVERIFY(surfB->isActivated());
    QVERIFY(!surfA->isActivated());
    QVERIFY(surfaceAdapter->zOrderForSurface(surfB) > surfaceAdapter->zOrderForSurface(surfA));
    if (adapter.seat()) {
        QCOMPARE(adapter.seat()->keyboardFocusSurface(), surfB->surface());
    }
    auto *frameBInit = findFrameForToplevelItem(findToplevelItemInLayer(clientLayer, surfB));
    QVERIFY(frameBInit != nullptr);
    QTRY_VERIFY(frameBInit->property("backdropSource").value<QObject *>() != backdropSource);

    // Alterna foco para A
    QSignalSpy activeSpy(surfaceAdapter, &WaylibSurfaceAdapter::activeSurfaceChanged);
    surfaceAdapter->activateSurface(surfA);
    QCOMPARE(surfaceAdapter->activeSurface(), surfA);
    QVERIFY(waitUntil([&]() { return surfA->isActivated() && !surfB->isActivated(); }, 3000));
    QVERIFY(surfaceAdapter->zOrderForSurface(surfA) > surfaceAdapter->zOrderForSurface(surfB));
    QVERIFY(activeSpy.count() >= 1);
    if (adapter.seat()) {
        QCOMPARE(adapter.seat()->keyboardFocusSurface(), surfA->surface());
    }

    // Minimizar A e restaurar via focusOrRestore
    surfaceAdapter->toggleMinimize(surfA);
    QVERIFY(surfaceAdapter->isMinimized(surfA));
    QCOMPARE(surfaceAdapter->activeSurface(), surfB);
    QVERIFY(waitUntil([&]() { return surfB->isActivated(); }, 3000));
    surfaceAdapter->focusOrRestore(surfA);
    QVERIFY(!surfaceAdapter->isMinimized(surfA));
    QCOMPARE(surfaceAdapter->activeSurface(), surfA);
    QVERIFY(waitUntil([&]() { return surfA->isActivated(); }, 3000));

    // Maximizar e restaurar A com auto-hide da Dock e redimensionamento da superfície
    auto *toplevelItemAInit = findToplevelItemInLayer(clientLayer, surfA);
    QVERIFY(toplevelItemAInit != nullptr);
    auto *frameAMaxTest = findFrameForToplevelItem(toplevelItemAInit);
    QVERIFY(frameAMaxTest != nullptr);
    const qreal preMaxX = frameAMaxTest->property("normalX").toReal();
    const qreal preMaxY = frameAMaxTest->property("normalY").toReal();
    const qreal preMaxW = frameAMaxTest->property("normalWidth").toReal();
    const qreal preMaxH = frameAMaxTest->property("normalHeight").toReal();

    QVERIFY(dockV2->isVisible());
    QMetaObject::invokeMethod(frameAMaxTest->findChild<QQuickItem *>(QStringLiteral("sgeTitleBar")), "maximizeRequested");
    QVERIFY(surfaceAdapter->isMaximized(surfA));
    QTRY_VERIFY(surfA->isMaximized());
    QCOMPARE(rootObj->property("hasMaximizedWindowInActiveWorkspace").toBool(), true);
    QTRY_VERIFY(!dockV2->isVisible());
    QTRY_COMPARE(qRound(frameAMaxTest->width()), renderWindow->width() - 16);
    QTRY_COMPARE(qRound(frameAMaxTest->height()), renderWindow->height() - 68);
    const QPointF frameAScenePos = frameAMaxTest->mapToScene(QPointF(0.0, 0.0));
    QCOMPARE(qRound(frameAScenePos.x()), 8);
    QCOMPARE(qRound(frameAScenePos.y()), 60);
    auto *clientViewportA = frameAMaxTest->findChild<QQuickItem *>(QStringLiteral("clientViewport"));
    QVERIFY(clientViewportA != nullptr);
    QTRY_VERIFY(surfA->getContentGeometry().width() > 320);
    QTRY_COMPARE(qRound(toplevelItemAInit->width()), qRound(clientViewportA->width()));
    QTRY_COMPARE(qRound(toplevelItemAInit->height()), qRound(clientViewportA->height()));

    surfaceAdapter->toggleMaximize(surfA);
    QVERIFY(!surfaceAdapter->isMaximized(surfA));
    QTRY_VERIFY(!surfA->isMaximized());
    QCOMPARE(rootObj->property("hasMaximizedWindowInActiveWorkspace").toBool(), false);
    QTRY_VERIFY(dockV2->isVisible());
    QCOMPARE(frameAMaxTest->property("normalX").toReal(), preMaxX);
    QCOMPARE(frameAMaxTest->property("normalY").toReal(), preMaxY);
    QCOMPARE(frameAMaxTest->property("normalWidth").toReal(), preMaxW);
    QCOMPARE(frameAMaxTest->property("normalHeight").toReal(), preMaxH);

    // Moldura VALO Glass V2, movimento livre sob TopBar/Dock e resize 8-direções
    auto *toplevelItemA = findToplevelItemInLayer(clientLayer, surfA);
    QVERIFY(toplevelItemA != nullptr);
    QVERIFY(toplevelItemA->subsurfacesVisible());
    auto *frameA = findFrameForToplevelItem(toplevelItemA);
    QVERIFY(frameA != nullptr);
    QVERIFY(frameA->property("radius").toReal() > 0.0);
    QVERIFY(frameA->findChild<QQuickItem *>(QStringLiteral("clientDecorationV2")) != nullptr);
    QVERIFY(frameA->findChild<QQuickItem *>(QStringLiteral("sgeTitleBar")) != nullptr);

    QVERIFY(!contentLayer->clip());
    frameA->setProperty("normalY", -48.0);
    QCOMPARE(frameA->property("normalY").toReal(), -48.0);
    QVERIFY(frameA->mapToScene(QPointF(0.0, 0.0)).y() < 53.0);
    frameA->setProperty("normalY", 500.0);
    QCOMPARE(frameA->property("normalY").toReal(), 500.0);
    QVERIFY(frameA->mapToScene(QPointF(0.0, frameA->height())).y() > renderWindow->height() - 137.0);
    frameA->setProperty("normalY", 24.0);

    for (const QString &edgeName : {
             QStringLiteral("top"), QStringLiteral("bottom"), QStringLiteral("left"), QStringLiteral("right"),
             QStringLiteral("topLeft"), QStringLiteral("bottomRight"), QStringLiteral("topRight"), QStringLiteral("bottomLeft")
         }) {
        auto *handle = findVisualChildByObjectName(frameA, QStringLiteral("resize_") + edgeName);
        QVERIFY2(handle != nullptr, qPrintable(edgeName));
        QVERIFY(handle->acceptHoverEvents());
    }
    const qreal origAX = frameA->property("normalX").toReal();
    const qreal origAW = frameA->property("normalWidth").toReal();
    QVERIFY(QMetaObject::invokeMethod(frameA, "beginResize",
                                      Q_ARG(QVariant, static_cast<int>(Qt::LeftEdge)),
                                      Q_ARG(QVariant, QPointF(origAX, 100.0))));
    QCOMPARE(adapter.cursorShapeKey(), QStringLiteral("resize-ew"));
    QVERIFY(QMetaObject::invokeMethod(frameA, "updateResize",
                                      Q_ARG(QVariant, QPointF(origAX - 40.0, 100.0))));
    QCOMPARE(frameA->property("normalWidth").toReal(), origAW + 40.0);
    QCOMPARE(frameA->property("normalX").toReal(), origAX - 40.0);
    QVERIFY(QMetaObject::invokeMethod(frameA, "finishResize"));
    QCOMPARE(adapter.cursorShapeKey(), QStringLiteral("default"));

    // cycleFocus + movimentação entre workspaces
    surfaceAdapter->activateSurface(surfB);
    QCOMPARE(surfaceAdapter->activeSurface(), surfB);
    surfaceAdapter->cycleFocus();
    QCOMPARE(surfaceAdapter->activeSurface(), surfA);
    QVERIFY(waitUntil([&]() { return surfA->isActivated(); }, 3000));

    auto *wsMgr = WorkspaceManagerService::instance();
    QVERIFY(wsMgr != nullptr);
    wsMgr->switchToWorkspace(0);
    surfaceAdapter->setSurfaceWorkspace(surfB, 1);
    QCOMPARE(surfaceAdapter->surfaceWorkspace(surfB), 1);

    wsMgr->switchToWorkspace(1);
    QTRY_COMPARE(wsMgr->currentWorkspace(), 1);
    QTRY_VERIFY(!wsMgr->isTransitioning());
    QVERIFY(!frameA->isVisible());
    QCOMPARE(surfaceAdapter->topVisibleSurfaceForWorkspace(1), surfB);
    surfaceAdapter->activateSurface(surfB);
    QCOMPARE(surfaceAdapter->activeSurface(), surfB);

    wsMgr->switchToWorkspace(0);
    QTRY_COMPARE(wsMgr->currentWorkspace(), 0);
    QTRY_VERIFY(!wsMgr->isTransitioning());
    QVERIFY(frameA->isVisible());
    QCOMPARE(surfaceAdapter->topVisibleSurfaceForWorkspace(0), surfA);

    // Fechamento limpo de A via botão SSD + validação de shutdown idempotente com B conectado (ARQ-01)
    auto *closeBtn = frameA->findChild<QQuickItem *>(QStringLiteral("closeToplevelButton"));
    QVERIFY(closeBtn != nullptr);
    QTRY_VERIFY(frameA->width() < 1000.0
                && closeBtn->mapToItem(frameA, QPointF(0.0, 0.0)).x() > 100.0
                && closeBtn->mapToItem(frameA, QPointF(0.0, 0.0)).x() < frameA->width());
    QVERIFY(closeBtn->isVisible());
    const QPointF closeCenter = closeBtn->mapToScene(closeBtn->boundingRect().center());
    QVERIFY(closeCenter.x() > 0.0 && closeCenter.y() > 0.0);
    adapter.cursor()->setPosition(closeCenter);

    surfaceAdapter->requestClose(surfA);
    QVERIFY(waitUntil([&]() {
        return surfaceAdapter->surfaceCount() == 1
               && clientA->state() == QProcess::NotRunning;
    }, 5000));
    QCOMPARE(clientA->exitStatus(), QProcess::NormalExit);
    QCOMPARE(clientA->exitCode(), 0);

    surfaceAdapter->setSurfaceMaximized(surfB, true, 1024, 640);
    surfaceAdapter->resizeSurface(surfB, 800, 520);
    m_session.resetRootObject();
    adapter.shutdown();
    QCoreApplication::processEvents();
    QVERIFY(!adapter.isRunning());
    QCOMPARE(adapter.outputAdapter()->outputCount(), 0);
    adapter.shutdown();
    m_session.shutdown();
    QVERIFY(!WaylibTestSession::hasOrphanXwayland());
}

int main(int argc, char *argv[]) {
    WServer::initializeQPA();
    QGuiApplication::setAttribute(Qt::AA_UseOpenGLES);
    QGuiApplication app(argc, argv);
    tst_WaylibWaylandE2E tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_WaylibWaylandE2E.moc"
