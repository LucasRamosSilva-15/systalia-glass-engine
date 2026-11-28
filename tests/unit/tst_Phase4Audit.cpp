#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <cmath>
#include <memory>

#include <wserver.h>

#include "compositor/waylib/WaylibOutputAdapter.hpp"
#include "graphics/v2/materials/ValoGlassItemV2.hpp"
#include "graphics/v2/backdrop/ValoBackdropProviderV2.hpp"
#include "services/windows/LiquidTilingService.hpp"
#include "services/windows/WorkspaceManagerService.hpp"

class tst_Phase4Audit : public QObject {
    Q_OBJECT

private slots:
    void workspaceOcclusionCullingAndVramPreservation();
    void tileSplitterStressAndG2FusedRadiiSafety();
    void waylibOutputAdapterInitialStateAndScaleContract();
};

void tst_Phase4Audit::workspaceOcclusionCullingAndVramPreservation() {
    using Systalia::Gfx::V2::ValoBackdropProviderV2;
    using Systalia::Gfx::V2::ValoGlassItemV2;

    WorkspaceManagerService wsManager;
    wsManager.setTotalWorkspaces(4);
    wsManager.switchToWorkspace(0);

    // Simula 4 workspaces com contentores de janela e chassis ópticos ValoGlassItemV2
    QQuickItem rootCanvas;
    std::vector<std::unique_ptr<QQuickItem>> containers;
    std::vector<ValoGlassItemV2 *> glassItems;

    auto dummyBackdropSource = std::make_unique<QQuickItem>(&rootCanvas);
    ValoBackdropProviderV2 sharedBackdrop;
    sharedBackdrop.setSource(dummyBackdropSource.get());

    for (int ws = 0; ws < 4; ++ws) {
        auto container = std::make_unique<QQuickItem>(&rootCanvas);
        container->setWidth(800.0);
        container->setHeight(520.0);

        auto *glass = new ValoGlassItemV2(container.get());
        glass->setWidth(800.0);
        glass->setHeight(520.0);
        glass->setBackdropProvider(&sharedBackdrop);

        wsManager.setWindowWorkspace(container.get(), ws);
        glassItems.push_back(glass);
        containers.push_back(std::move(container));
    }

    // 1. Em repouso no Workspace 0 (scrollOffset = 0, screenWidth = 1920):
    // Apenas o Workspace 0 está dentro do frustum visível (|xViewport| < 1920).
    wsManager.setTransitioning(false);
    const int visibleAtZero = wsManager.applyViewportCulling(0.0, 1920.0);
    QCOMPARE(visibleAtZero, 1);
    QCOMPARE(wsManager.activeVisibleWindowCount(), 1);

    QVERIFY(containers[0]->isVisible());
    QCOMPARE(glassItems[0]->backdropProvider(), &sharedBackdrop);

    for (int ws = 1; ws < 4; ++ws) {
        const auto idx = static_cast<size_t>(ws);
        QVERIFY(!containers[idx]->isVisible());
        // O provedor de backdrop permanece vinculado mesmo quando o container está fora do viewport
        QCOMPARE(glassItems[idx]->backdropProvider(), &sharedBackdrop);
        glassItems[idx]->setIor(1.52f);
        glassItems[idx]->setCausticIntensity(0.85f);
        QCOMPARE(glassItems[idx]->ior(), 1.52f);
    }

    // 2. Durante transição hidrodinâmica entre Workspace 0 e Workspace 1 (viewportOffset = -960):
    // Ambos os Workspaces 0 (xViewport = -960) e 1 (xViewport = +960) cruzam o frustum visível;
    // Workspaces 2 e 3 permanecem ocultos.
    wsManager.setTransitioning(true);
    const int visibleMidTransition = wsManager.applyViewportCulling(-960.0, 1920.0);
    QCOMPARE(visibleMidTransition, 2);
    QVERIFY(containers[0]->isVisible());
    QVERIFY(containers[1]->isVisible());
    QVERIFY(!containers[2]->isVisible());
    QVERIFY(!containers[3]->isVisible());

    // 3. Ao concluir transição para o Workspace 2 (viewportOffset = -3840):
    wsManager.switchToWorkspace(2);
    wsManager.setTransitioning(false);
    const int visibleAtTwo = wsManager.applyViewportCulling(-2.0 * 1920.0, 1920.0);
    QCOMPARE(visibleAtTwo, 1);
    QVERIFY(!containers[0]->isVisible());
    QVERIFY(!containers[1]->isVisible());
    QVERIFY(containers[2]->isVisible());
    QVERIFY(!containers[3]->isVisible());
    QCOMPARE(glassItems[2]->backdropProvider(), &sharedBackdrop);
}

void tst_Phase4Audit::tileSplitterStressAndG2FusedRadiiSafety() {
    LiquidTilingService tiling;
    tiling.setTargetRefreshRateHz(60);
    tiling.resetConfigureAuditCounters();

    const QRectF available(12.0, 56.0, 1896.0, 900.0);

    // Simula 100 atualizações rápidas consecutivas de splitRatio entre 0.1 e 0.9
    for (int i = 0; i < 100; ++i) {
        const qreal rawRatio = 0.1 + (0.8 * static_cast<qreal>(i) / 99.0);
        tiling.setSplitRatio(rawRatio);

        // Verifica limites estritos [0.20, 0.80]
        QVERIFY(tiling.splitRatio() >= 0.20 - 1e-6);
        QVERIFY(tiling.splitRatio() <= 0.80 + 1e-6);

        // Verifica conservação de largura: Left + Right + Gap == AvailableWidth
        const QRectF leftRect = tiling.getSnapGeometry(
            LiquidTilingService::SnapLeft, available, tiling.splitRatio());
        const QRectF rightRect = tiling.getSnapGeometry(
            LiquidTilingService::SnapRight, available, tiling.splitRatio());
        const qreal totalWidth = leftRect.width() + rightRect.width() + tiling.splitterGap();
        QVERIFY(std::abs(totalWidth - available.width()) <= 1e-4);

        // Simula pedido interativo de redimensionamento durante arraste
        tiling.shouldDispatchInteractiveResize(true);
    }

    // O throttling V-Blank deve ter filtrado a grande maioria das 100 chamadas síncronas
    QVERIFY(tiling.throttledConfigureCount() > 80);
    QVERIFY(tiling.dispatchedConfigureCount() >= 1);

    // Ao soltar o divisor (interactive = false), o despacho final é sempre imediato
    QVERIFY(tiling.shouldDispatchInteractiveResize(false));

    // Validação algébrica dos raios fundidos G² em todas as zonas de acoplamento
    const LiquidTilingService::SnapZone zones[] = {
        LiquidTilingService::SnapNone,
        LiquidTilingService::SnapLeft,
        LiquidTilingService::SnapRight,
        LiquidTilingService::SnapTop,
        LiquidTilingService::SnapTopLeft,
        LiquidTilingService::SnapTopRight,
        LiquidTilingService::SnapBottomLeft,
        LiquidTilingService::SnapBottomRight
    };

    for (const auto zone : zones) {
        const QVector4D radii = tiling.calculateFusedRadii(static_cast<int>(zone), 22.0f);
        QVERIFY(tiling.isValidFusedRadii(radii));

        // Testa pontos críticos nos 4 cantos, centro e origem para garantir ausência de NaN/Inf
        const QPointF testPoints[] = {
            QPointF(0.0, 0.0),
            QPointF(400.0, 300.0),
            QPointF(-400.0, 300.0),
            QPointF(400.0, -300.0),
            QPointF(-400.0, -300.0),
            QPointF(199.9999, 149.9999)
        };
        for (const QPointF &pt : testPoints) {
            const float sdf = tiling.evaluateSafeG2Distance(
                pt, QSizeF(400.0, 300.0), radii);
            QVERIFY(std::isfinite(sdf));
            QVERIFY(!std::isnan(sdf));
        }
    }
}

void tst_Phase4Audit::waylibOutputAdapterInitialStateAndScaleContract() {
    using Systalia::Compositor::WaylibBackend::WaylibOutputAdapter;
    WAYLIB_SERVER_NAMESPACE::WServer server;
    WaylibOutputAdapter outputAdapter(&server);

    QCOMPARE(outputAdapter.outputCount(), 0);
    QVERIFY(outputAdapter.primaryOutput() == nullptr);
    QCOMPARE(outputAdapter.primaryOutputScale(), 1.0);
    QCOMPARE(outputAdapter.outputScale(nullptr), 1.0);
    QVERIFY(outputAdapter.outputLayout() != nullptr);
    QVERIFY(outputAdapter.outputCreator() != nullptr);

    outputAdapter.reset();
    QCOMPARE(outputAdapter.outputCount(), 0);
}

QTEST_MAIN(tst_Phase4Audit)
#include "tst_Phase4Audit.moc"
