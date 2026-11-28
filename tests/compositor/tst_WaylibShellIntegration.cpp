#include <QtTest>

#include "WaylibTestHarness.hpp"
#include "services/system/SystemTelemetryService.hpp"
#include "services/windows/WorkspaceManagerService.hpp"
#include "theme/tokens/ValoTokens.hpp"

#include <wcursor.h>
#include <woutputviewport.h>
#include <wseat.h>
#include <wxdgdecorationmanager.h>

extern "C" {
#define static
#include <wlr/backend/headless.h>
#include <wlr/backend/multi.h>
#include <wlr/interfaces/wlr_keyboard.h>
#undef static
}

#include <QSignalSpy>

using namespace Systalia::Tests;

class tst_WaylibShellIntegration final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void shellChromeLayersAndBackdropSeparation();
    void internalWindowsFlowMenuAndResizeHandles();
    void valoV2TokensSvgAssetsAndIdleTimers();
    void multiOutputHotplugAndPrimaryPromotion();
    void virtualInputDeviceRoutingToSeat();

private:
    WaylibTestSession m_session;
};

void tst_WaylibShellIntegration::initTestCase() {
    QString err;
    QVERIFY2(m_session.startHeadless(QStringLiteral("systalia-waylib-shell"), &err), qPrintable(err));
    QTRY_VERIFY(m_session.adapter()->outputAdapter()->outputCount() >= 1);
}

void tst_WaylibShellIntegration::cleanupTestCase() {
    m_session.shutdown();
}

void tst_WaylibShellIntegration::shellChromeLayersAndBackdropSeparation() {
    WaylibCompositorAdapter &adapter = *m_session.adapter();
    WOutputRenderWindow *renderWindow = m_session.renderWindow();

    auto *contentLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("desktopContentLayer"));
    auto *backdropSource = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibDesktopBackdropSource"));
    auto *overlayBackdropSource = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibOverlayCompositeBackdropSource"));
    auto *chromeLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("shellChromeLayer"));
    auto *topBar = renderWindow->findChild<QQuickItem *>(QStringLiteral("topBar"));
    auto *dockV2 = renderWindow->findChild<QQuickItem *>(QStringLiteral("valoDockV2"));
    auto *clientLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibClientLayer"));
    QVERIFY2(contentLayer != nullptr, "desktopContentLayer não encontrado na shell nested");
    QVERIFY2(backdropSource != nullptr, "waylibDesktopBackdropSource não encontrado na shell nested");
    QVERIFY2(overlayBackdropSource != nullptr, "waylibOverlayCompositeBackdropSource não encontrado na shell nested");
    QVERIFY2(chromeLayer != nullptr, "shellChromeLayer não encontrado na shell nested");
    QVERIFY2(topBar != nullptr, "SystaliaTopBarV2 não encontrado na shell nested");
    QVERIFY2(dockV2 != nullptr, "SystaliaDockV2 não encontrado na shell nested");
    QVERIFY(clientLayer != nullptr);

    QCOMPARE(dockV2->property("dockItemCount").toInt(), 5);
    QCOMPARE(backdropSource->property("sourceItem").value<QQuickItem *>(), contentLayer);
    QCOMPARE(topBar->property("backdropSource").value<QQuickItem *>(), overlayBackdropSource);
    QCOMPARE(dockV2->property("backdropSource").value<QQuickItem *>(), overlayBackdropSource);
    QVERIFY(topBar->property("blurProfile").toInt() >= 1);
    QVERIFY(dockV2->property("blurProfile").toInt() >= 1);
    QVERIFY2(contentLayer->findChild<QQuickItem *>(QStringLiteral("topBar")) == nullptr,
             "Loop de feedback detectado: topBar dentro de desktopContentLayer");
    QVERIFY2(contentLayer->findChild<QQuickItem *>(QStringLiteral("valoDockV2")) == nullptr,
             "Loop de feedback detectado: valoDockV2 dentro de desktopContentLayer");

    // TopBar limpa com branding SDE-KWIN | VALO sem título duplicado
    QCOMPARE(topBar->property("activeWindowTitle").toString(), QString());
    auto *brandingLabel = topBar->findChild<QQuickItem *>(QStringLiteral("desktopBrandingLabel"));
    QVERIFY(brandingLabel != nullptr);
    QCOMPARE(brandingLabel->property("text").toString(), QStringLiteral("SDE-KWIN | VALO"));
    auto *activeTitleLabel = topBar->findChild<QQuickItem *>(QStringLiteral("activeWindowTitleLabel"));
    QVERIFY(activeTitleLabel != nullptr);
    QVERIFY(!activeTitleLabel->isVisible());

    // waylibWindowStrip removido
    QVERIFY(renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibWindowStrip")) == nullptr);

    // Geometria integral da Dock dentro do viewport
    const QPointF dockTopLeft = dockV2->mapToScene(QPointF(0.0, 0.0));
    QVERIFY2(dockTopLeft.y() >= 0.0, "Dock não pode sair pela borda superior");
    QVERIFY2(dockTopLeft.y() + dockV2->height() <= renderWindow->height() - 8.0,
             "Dock cortada na borda inferior");

    // Vínculo WSeat / WCursor / WOutputLayout
    QVERIFY(adapter.seat() != nullptr);
    QVERIFY(adapter.cursor() != nullptr);
    QCOMPARE(adapter.seat()->cursor(), adapter.cursor());
    QCOMPARE(adapter.cursor()->layout(), adapter.outputAdapter()->outputLayout());
    QVERIFY(adapter.cursor()->isVisible());
    QCOMPARE(adapter.cursor()->eventWindow(), static_cast<QWindow *>(renderWindow));
    QCOMPARE(adapter.seat()->keyboardFocusWindow(), static_cast<QWindow *>(renderWindow));
    QVERIFY(adapter.xdgDecorationManager() != nullptr);
    QCOMPARE(adapter.xdgDecorationManager()->preferredMode(), WXdgDecorationManager::Server);

    QTRY_COMPARE(adapter.outputAdapter()->primaryOutputSize(), QSize(1280, 760));
    QVERIFY(adapter.outputAdapter()->primaryOutput() != nullptr);
    QVERIFY(adapter.outputAdapter()->primaryOutput()->forceSoftwareCursor());
    QVERIFY(adapter.outputAdapter()->primaryOutput()->cursorList().contains(adapter.cursor()));

    // Redimensionamento dinâmico do output nested (1920x1040) e restauração para 1280x760
    QVERIFY(adapter.outputAdapter()->requestOutputResize(1920, 1040));
    QTRY_COMPARE(adapter.outputAdapter()->primaryOutputSize(), QSize(1920, 1040));
    QTRY_COMPARE(qRound(renderWindow->width()), 1920);
    QTRY_COMPARE(qRound(renderWindow->height()), 1040);
    QCOMPARE(qRound(contentLayer->width()), 1920);
    QCOMPARE(qRound(contentLayer->height()), 1040);
    QCOMPARE(backdropSource->property("textureSize").toSize(), QSize(1920, 1040));
    QCOMPARE(qRound(topBar->width()), 1920 - 16);
    QVERIFY(dockV2->mapToScene(QPointF(0.0, 0.0)).y() + dockV2->height() <= 1040.0 - 8.0);
    if (auto *viewport = renderWindow->findChild<WOutputViewport *>(QStringLiteral("waylibOutputViewport"))) {
        QCOMPARE(qRound(viewport->width()), 1920);
        QCOMPARE(qRound(viewport->height()), 1040);
    }

    QVERIFY(adapter.outputAdapter()->requestOutputResize(1280, 760));
    QTRY_COMPARE(adapter.outputAdapter()->primaryOutputSize(), QSize(1280, 760));
    QTRY_COMPARE(qRound(renderWindow->width()), 1280);
    QTRY_COMPARE(qRound(renderWindow->height()), 760);
}

void tst_WaylibShellIntegration::internalWindowsFlowMenuAndResizeHandles() {
    WaylibCompositorAdapter &adapter = *m_session.adapter();
    QQmlApplicationEngine &engine = *m_session.engine();
    QObject *rootObj = m_session.rootObject();
    WOutputRenderWindow *renderWindow = m_session.renderWindow();

    auto *backdropSource = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibDesktopBackdropSource"));
    auto *overlayBackdropSource = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibOverlayCompositeBackdropSource"));
    auto *chromeLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("shellChromeLayer"));
    auto *topBar = renderWindow->findChild<QQuickItem *>(QStringLiteral("topBar"));
    auto *dockV2 = renderWindow->findChild<QQuickItem *>(QStringLiteral("valoDockV2"));
    auto *controlCenter = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibControlCenterV2"));
    auto *materialWindow = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibMaterialWindow"));
    auto *filesWindow = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibFilesWindowV2"));
    auto *internalLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibInternalWindowsLayer"));
    auto *flowMenu = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibFlowMenu"));
    auto *notificationHost = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibNotificationHost"));
    auto *brightnessDimmer = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibSoftwareBrightnessDimmer"));
    auto *internalBackdrop = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibInternalWindowBackdropV2"));
    QVERIFY(controlCenter && materialWindow && filesWindow && internalLayer && chromeLayer);
    QVERIFY(flowMenu && notificationHost && brightnessDimmer && internalBackdrop);

    // Control Center Window (Dock) vs Quick Menu (TopBar)
    QVERIFY(!materialWindow->property("visible").toBool());
    QVERIFY(QMetaObject::invokeMethod(dockV2, "settingsRequested"));
    QVERIFY(materialWindow->property("visible").toBool());
    QVERIFY(dockV2->property("settingsOpen").toBool());
    QCOMPARE(materialWindow->property("backdropSource").value<QObject *>(), backdropSource);
    QVERIFY(internalLayer->z() < chromeLayer->z());
    QVERIFY(materialWindow->z() < dockV2->z());
    QVERIFY(materialWindow->x() >= 0.0 && materialWindow->y() >= 60.0);
    QVERIFY(materialWindow->x() + materialWindow->width() <= 1280.0);
    QVERIFY(materialWindow->y() + materialWindow->height() <= 760.0);
    QVERIFY(!controlCenter->property("opened").toBool());

    QVERIFY(QMetaObject::invokeMethod(topBar, "controlCenterRequested"));
    QVERIFY(controlCenter->property("opened").toBool());
    QVERIFY(controlCenter->property("visible").toBool());
    QCOMPARE(controlCenter->property("backdropSource").value<QObject *>(), overlayBackdropSource);
    QVERIFY(QMetaObject::invokeMethod(topBar, "controlCenterRequested"));
    QVERIFY(!controlCenter->property("opened").toBool());

    // Sobreposição FilesWindow + MaterialWindow -> ValoInternalWindowBackdropV2 ativo
    QVERIFY(!filesWindow->property("visible").toBool());
    QVERIFY(QMetaObject::invokeMethod(dockV2, "filesRequested"));
    QVERIFY(filesWindow->property("visible").toBool());
    QVERIFY(dockV2->property("filesVisible").toBool());
    QVERIFY(filesWindow->z() < dockV2->z());
    filesWindow->setX(120.0);
    materialWindow->setX(220.0);
    QTRY_VERIFY(internalBackdrop->property("compositeAvailable").toBool());
    QVERIFY(filesWindow->z() > materialWindow->z());
    QVERIFY(filesWindow->property("backdropSource").value<QObject *>() != backdropSource);
    QCOMPARE(materialWindow->property("backdropSource").value<QObject *>(), backdropSource);

    // ShellResizeHandles 8-direções em FilesWindow e MaterialWindow
    const QStringList eightEdges = {
        QStringLiteral("top"), QStringLiteral("bottom"), QStringLiteral("left"), QStringLiteral("right"),
        QStringLiteral("topLeft"), QStringLiteral("bottomRight"), QStringLiteral("topRight"), QStringLiteral("bottomLeft")
    };
    auto *filesHandles = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibFilesResizeHandles"));
    auto *materialHandles = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibMaterialResizeHandles"));
    QVERIFY(filesHandles != nullptr && materialHandles != nullptr);
    for (const QString &edgeName : eightEdges) {
        QVERIFY(findVisualChildByObjectName(filesHandles, QStringLiteral("internalResize_") + edgeName) != nullptr);
        QVERIFY(findVisualChildByObjectName(materialHandles, QStringLiteral("internalResize_") + edgeName) != nullptr);
    }
    const qreal origFilesW = filesWindow->width();
    QVERIFY(QMetaObject::invokeMethod(filesHandles, "begin",
                                      Q_ARG(QVariant, static_cast<int>(Qt::RightEdge)),
                                      Q_ARG(QVariant, QPointF(origFilesW, 200.0))));
    QVERIFY(QMetaObject::invokeMethod(filesHandles, "move",
                                      Q_ARG(QVariant, static_cast<int>(Qt::RightEdge)),
                                      Q_ARG(QVariant, QPointF(origFilesW + 50.0, 200.0))));
    QCOMPARE(filesWindow->width(), origFilesW + 50.0);
    QVERIFY(QMetaObject::invokeMethod(filesHandles, "finish"));

    // Maximização/restauração das janelas internas com auto-hide da Dock
    const QRectF origFilesRect(filesWindow->x(), filesWindow->y(), filesWindow->width(), filesWindow->height());
    QVERIFY(QMetaObject::invokeMethod(rootObj, "toggleFileWindowMaximized"));
    QCOMPARE(rootObj->property("filesWindowMaximized").toBool(), true);
    QCOMPARE(qRound(filesWindow->x()), 8);
    QCOMPARE(qRound(filesWindow->y()), 60);
    QCOMPARE(qRound(filesWindow->width()), renderWindow->width() - 16);
    QCOMPARE(qRound(filesWindow->height()), renderWindow->height() - 68);
    QTRY_VERIFY(!dockV2->isVisible());
    QVERIFY(QMetaObject::invokeMethod(rootObj, "toggleFileWindowMaximized"));
    QCOMPARE(rootObj->property("filesWindowMaximized").toBool(), false);
    QCOMPARE(filesWindow->x(), origFilesRect.x());
    QCOMPARE(filesWindow->y(), origFilesRect.y());
    QCOMPARE(filesWindow->width(), origFilesRect.width());
    QCOMPARE(filesWindow->height(), origFilesRect.height());
    QTRY_VERIFY(dockV2->isVisible());
    QVERIFY(QMetaObject::invokeMethod(rootObj, "minimizeFileWindow"));

    const QRectF origMatRect(materialWindow->x(), materialWindow->y(), materialWindow->width(), materialWindow->height());
    QVERIFY(QMetaObject::invokeMethod(rootObj, "toggleMaterialWindowMaximized"));
    QCOMPARE(rootObj->property("materialWindowMaximized").toBool(), true);
    QCOMPARE(qRound(materialWindow->x()), 8);
    QCOMPARE(qRound(materialWindow->y()), 60);
    QCOMPARE(qRound(materialWindow->width()), renderWindow->width() - 16);
    QCOMPARE(qRound(materialWindow->height()), renderWindow->height() - 68);
    QTRY_VERIFY(!dockV2->isVisible());
    QVERIFY(QMetaObject::invokeMethod(rootObj, "toggleMaterialWindowMaximized"));
    QCOMPARE(rootObj->property("materialWindowMaximized").toBool(), false);
    QCOMPARE(materialWindow->x(), origMatRect.x());
    QCOMPARE(materialWindow->y(), origMatRect.y());
    QCOMPARE(materialWindow->width(), origMatRect.width());
    QCOMPARE(materialWindow->height(), origMatRect.height());
    QTRY_VERIFY(dockV2->isVisible());
    QVERIFY(QMetaObject::invokeMethod(rootObj, "minimizeMaterialWindow"));

    // FlowMenu, AppRegistry, desktopIcons e FPS ativo
    QVERIFY(engine.imageProvider(QStringLiteral("desktopIcons")) != nullptr);
    QVERIFY(engine.singletonInstance<AppRegistryService *>(
                QStringLiteral("Systalia.System"), QStringLiteral("AppRegistry")) != nullptr);
    QVERIFY(!flowMenu->property("opened").toBool());
    QVERIFY(QMetaObject::invokeMethod(topBar, "launcherRequested"));
    QVERIFY(flowMenu->property("opened").toBool());
    QVERIFY(flowMenu->property("visible").toBool());
    QCOMPARE(flowMenu->property("backdropSource").value<QObject *>(), overlayBackdropSource);
    QVERIFY(QMetaObject::invokeMethod(flowMenu, "close"));
    QVERIFY(!flowMenu->property("opened").toBool());

    auto *telemetry = engine.singletonInstance<SystemTelemetryService *>(
        QStringLiteral("Systalia.System"), QStringLiteral("SystemTelemetry"));
    QVERIFY(telemetry != nullptr);
    for (int i = 0; i < 6; ++i) {
        renderWindow->update();
        QCoreApplication::processEvents();
    }
    QTRY_VERIFY_WITH_TIMEOUT(telemetry->fps() > 0, 2500);

    // Alternador de quadros na TopBar
    auto *pill1 = findVisualChildByObjectName(topBar, QStringLiteral("workspacePillMouseArea_1"));
    auto *pill0 = findVisualChildByObjectName(topBar, QStringLiteral("workspacePillMouseArea_0"));
    QVERIFY(pill1 != nullptr && pill0 != nullptr);
    auto *wsMgr = WorkspaceManagerService::instance();
    QVERIFY(wsMgr != nullptr);
    QCOMPARE(wsMgr->currentWorkspace(), 0);
    QVERIFY(pill1->isVisible() && pill1->isEnabled());
    QCOMPARE(pill1->height(), 26.0);
    QCOMPARE(pill1->property("cursorShape").toInt(), static_cast<int>(Qt::PointingHandCursor));
    wsMgr->switchToWorkspace(1);
    QVERIFY(QMetaObject::invokeMethod(topBar, "workspaceSelected", Q_ARG(int, 1)));
    QTRY_COMPARE(wsMgr->currentWorkspace(), 1);
    QTRY_VERIFY(!wsMgr->isTransitioning());
    wsMgr->switchToWorkspace(0);
    QVERIFY(QMetaObject::invokeMethod(topBar, "workspaceSelected", Q_ARG(int, 0)));
    QTRY_COMPARE(wsMgr->currentWorkspace(), 0);
    QTRY_VERIFY(!wsMgr->isTransitioning());

    // Hotspots e estados do cursor de software
    auto *cursorLayer = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibCursorOverlayLayer"));
    auto *cursorArrow = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibSoftwarePointer"));
    QVERIFY(cursorLayer != nullptr && cursorArrow != nullptr);
    adapter.cursor()->setPosition(QPointF(240.0, 180.0));
    QCOMPARE(cursorArrow->property("cursorState").toString(), QStringLiteral("default"));
    QCOMPARE(cursorArrow->property("hotspotX").toReal(), 1.0);
    QCOMPARE(cursorArrow->property("hotspotY").toReal(), 1.0);
    QCOMPARE(cursorArrow->position(), QPointF(239.0, 179.0));

    adapter.cursor()->setPosition(QPointF(300.0, 220.0));
    adapter.setCompositorCursorOverride(QStringLiteral("resize-ew"));
    QCOMPARE(cursorArrow->property("cursorState").toString(), QStringLiteral("resize-ew"));
    QCOMPARE(cursorArrow->property("hotspotX").toReal(), 13.0);
    QCOMPARE(cursorArrow->property("hotspotY").toReal(), 12.0);
    QCOMPARE(cursorArrow->position(), QPointF(287.0, 208.0));
    adapter.setCompositorCursorOverride(QStringLiteral("pointer"));
    QCOMPARE(cursorArrow->property("hotspotX").toReal(), 7.0);
    QCOMPARE(cursorArrow->property("hotspotY").toReal(), 2.0);
    adapter.setCompositorCursorOverride(QStringLiteral("busy"));
    QCOMPARE(cursorArrow->property("cursorState").toString(), QStringLiteral("busy"));
    adapter.setCompositorCursorOverride(QString());
    QCOMPARE(cursorArrow->property("cursorState").toString(), QStringLiteral("default"));
}

void tst_WaylibShellIntegration::valoV2TokensSvgAssetsAndIdleTimers() {
    WaylibCompositorAdapter &adapter = *m_session.adapter();
    QObject *rootObj = m_session.rootObject();
    WOutputRenderWindow *renderWindow = m_session.renderWindow();

    auto *wallpaperImg = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibWallpaperImage"));
    auto *wallpaperBackdrop = renderWindow->findChild<QObject *>(QStringLiteral("waylibWallpaperBackdropSource"));
    QVERIFY(wallpaperImg != nullptr && wallpaperBackdrop != nullptr);
    const QString wpSource = wallpaperImg->property("source").toUrl().toString();
    QVERIFY2(wpSource.endsWith(QStringLiteral("valo-ocean-atmosphere.svg")), qPrintable(wpSource));
    QVERIFY(!wpSource.endsWith(QStringLiteral(".png")));
    QVERIFY(!QFile::exists(QStringLiteral(":/qt/qml/Systalia/Engine/src/qml/assets/figma/valo-ocean-atmosphere.png")));
    QVERIFY(!QFile::exists(QStringLiteral(":/qt/qml/Systalia/Engine/src/qml/theme/SystaliaTheme.qml")));

    for (QTimer *timer : rootObj->findChildren<QTimer *>()) {
        QVERIFY2(!(timer->isActive() && timer->interval() <= 20),
                 "Nenhum timer contínuo de 60Hz (animTimer) deve rodar em idle");
    }

    auto *dockCheck = renderWindow->findChild<QQuickItem *>(QStringLiteral("valoDockV2"));
    auto *filesCheck = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibFilesWindowV2"));
    auto *matCheck = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibMaterialWindow"));
    QVERIFY(dockCheck && filesCheck && matCheck);
    QCOMPARE(dockCheck->property("surfaceOpacity").toReal(), Systalia::ValoTokens::opacityGlassDock);
    QCOMPARE(filesCheck->property("surfaceOpacity").toReal(), Systalia::ValoTokens::opacityGlassInternalWindow);
    QCOMPARE(matCheck->property("surfaceOpacity").toReal(), Systalia::ValoTokens::opacityGlassInternalWindow);

    QCOMPARE(rootObj->property("neededClientBackdropStages").toInt(), 0);
    QVERIFY(adapter.outputAdapter()->primaryOutputScale() > 0.0);

    auto *internalBackdrop = renderWindow->findChild<QQuickItem *>(QStringLiteral("waylibInternalWindowBackdropV2"));
    QVERIFY(internalBackdrop != nullptr);
    const qreal origDpr = internalBackdrop->property("devicePixelRatio").toReal();
    internalBackdrop->setProperty("devicePixelRatio", 1.5);
    auto *pairGrab = internalBackdrop->findChild<QQuickItem *>(QStringLiteral("internalPairBackdropCaptureV2"));
    QVERIFY(pairGrab != nullptr);
    QCOMPARE(pairGrab->property("textureSize").toSize(),
             QSize(qRound(internalBackdrop->width() * 1.5), qRound(internalBackdrop->height() * 1.5)));
    internalBackdrop->setProperty("devicePixelRatio", origDpr);
}

void tst_WaylibShellIntegration::multiOutputHotplugAndPrimaryPromotion() {
    WaylibCompositorAdapter &adapter = *m_session.adapter();
    WaylibOutputAdapter *outputAdapter = adapter.outputAdapter();
    QVERIFY(outputAdapter != nullptr);
    QCOMPARE(adapter.activeBackendKind(), QStringLiteral("headless"));
    QCOMPARE(outputAdapter->outputCount(), 1);

    const QVariantList initialSnap = outputAdapter->outputsSnapshot();
    QCOMPARE(initialSnap.size(), 1);
    const QVariantMap firstMap = initialSnap.first().toMap();
    QVERIFY(!firstMap.value(QStringLiteral("name")).toString().isEmpty());
    QVERIFY(firstMap.value(QStringLiteral("width")).toInt() > 0);
    QVERIFY(firstMap.value(QStringLiteral("height")).toInt() > 0);
    QVERIFY(firstMap.value(QStringLiteral("scale")).toReal() > 0.0);
    QCOMPARE(firstMap.value(QStringLiteral("primary")).toBool(), true);

    WOutput *firstPrimary = outputAdapter->primaryOutput();
    QVERIFY(firstPrimary != nullptr && firstPrimary->handle() != nullptr);

    QSignalSpy outputsChangedSpy(outputAdapter, &WaylibOutputAdapter::outputsChanged);
    QSignalSpy primaryChangedSpy(outputAdapter, &WaylibOutputAdapter::primaryOutputChanged);

    // Hotplug: localiza o child backend headless dentro do wlr_multi_backend e adiciona 2ª saída (1024x600)
    wlr_backend *headlessBackend = nullptr;
    if (wlr_backend_is_multi(adapter.backend()->handle())) {
        wlr_multi_for_each_backend(
            adapter.backend()->handle(),
            [](wlr_backend *sub, void *data) {
                if (wlr_backend_is_headless(sub)) {
                    *static_cast<wlr_backend **>(data) = sub;
                }
            },
            &headlessBackend);
    } else if (wlr_backend_is_headless(adapter.backend()->handle())) {
        headlessBackend = adapter.backend()->handle();
    }
    QVERIFY(headlessBackend != nullptr);
    wlr_output *secondWlrOut = wlr_headless_add_output(headlessBackend, 1024, 600);
    QVERIFY(secondWlrOut != nullptr);
    QTRY_COMPARE(outputAdapter->outputCount(), 2);
    QVERIFY(outputsChangedSpy.count() >= 1);

    const QVariantList twoSnap = outputAdapter->outputsSnapshot();
    QCOMPARE(twoSnap.size(), 2);
    QCOMPARE(outputAdapter->outputModel()->rowCount(), 2);
    QCOMPARE(twoSnap.at(0).toMap().value(QStringLiteral("primary")).toBool(), true);
    QCOMPARE(twoSnap.at(1).toMap().value(QStringLiteral("primary")).toBool(), false);
    QCOMPARE(twoSnap.at(1).toMap().value(QStringLiteral("width")).toInt(), 1024);
    QCOMPARE(twoSnap.at(1).toMap().value(QStringLiteral("height")).toInt(), 600);
    QVERIFY(twoSnap.at(1).toMap().value(QStringLiteral("x")).toInt() > 0);
    QTRY_VERIFY(countVisualChildrenByObjectName(
                    m_session.renderWindow()->contentItem(),
                    QStringLiteral("waylibSecondaryOutputSurface")) >= 2);
    QTRY_VERIFY(countVisualChildrenByObjectName(
                    m_session.renderWindow()->contentItem(),
                    QStringLiteral("waylibOutputViewport")) >= 2);

    // Desconecta a saída primária atual -> promoção automática da segunda saída
    wlr_output_destroy(firstPrimary->handle());
    QTRY_COMPARE(outputAdapter->outputCount(), 1);
    QCOMPARE(outputAdapter->outputModel()->rowCount(), 1);
    QVERIFY(primaryChangedSpy.count() >= 1);
    QVERIFY(outputAdapter->primaryOutput() != nullptr);
    QVERIFY(outputAdapter->primaryOutput() != firstPrimary);
    QTRY_COMPARE(outputAdapter->primaryOutputSize(), QSize(1024, 600));

    const QVariantList promotedSnap = outputAdapter->outputsSnapshot();
    QCOMPARE(promotedSnap.size(), 1);
    QCOMPARE(promotedSnap.first().toMap().value(QStringLiteral("primary")).toBool(), true);
    QCOMPARE(promotedSnap.first().toMap().value(QStringLiteral("width")).toInt(), 1024);
    QCOMPARE(promotedSnap.first().toMap().value(QStringLiteral("height")).toInt(), 600);

    QVERIFY(outputAdapter->requestOutputResize(1280, 760));
    QTRY_COMPARE(outputAdapter->primaryOutputSize(), QSize(1280, 760));
}

void tst_WaylibShellIntegration::virtualInputDeviceRoutingToSeat() {
    WaylibCompositorAdapter &adapter = *m_session.adapter();
    QVERIFY(adapter.backend() != nullptr && adapter.backend()->handle() != nullptr);
    QVERIFY(adapter.seat() != nullptr);

    wlr_backend *headlessBackend = nullptr;
    if (wlr_backend_is_multi(adapter.backend()->handle())) {
        wlr_multi_for_each_backend(
            adapter.backend()->handle(),
            [](wlr_backend *sub, void *data) {
                if (wlr_backend_is_headless(sub)) {
                    *static_cast<wlr_backend **>(data) = sub;
                }
            },
            &headlessBackend);
    } else if (wlr_backend_is_headless(adapter.backend()->handle())) {
        headlessBackend = adapter.backend()->handle();
    }
    QVERIFY(headlessBackend != nullptr);

    const int initialCount = adapter.attachedInputDeviceCount();
    QSignalSpy inputSpy(&adapter, &WaylibCompositorAdapter::inputDevicesChanged);

    static const wlr_keyboard_impl kbdImpl {
        .name = "systalia-virtual-kbd",
        .led_update = nullptr,
    };
    wlr_keyboard kbd {};
    wlr_keyboard_init(&kbd, &kbdImpl, "systalia-virtual-kbd");

    wl_signal_emit_mutable(&headlessBackend->events.new_input, &kbd.base);
    QTRY_COMPARE(adapter.attachedInputDeviceCount(), initialCount + 1);
    QVERIFY(inputSpy.count() >= 1);
    QVERIFY(adapter.seat()->keyboard() != nullptr);

    wlr_keyboard_finish(&kbd);
    QTRY_COMPARE(adapter.attachedInputDeviceCount(), initialCount);
}

int main(int argc, char *argv[]) {
    WServer::initializeQPA();
    QGuiApplication::setAttribute(Qt::AA_UseOpenGLES);
    QGuiApplication app(argc, argv);
    tst_WaylibShellIntegration tc;
    return QTest::qExec(&tc, argc, argv);
}

#include "tst_WaylibShellIntegration.moc"
