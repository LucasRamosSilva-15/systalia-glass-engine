#include "ValoBackdropProviderV2.hpp"
#include "ValoGpuBlurPipelineV2.hpp"
#include <QPainter>
#include <QLinearGradient>
#include <rhi/qrhi.h>
#include <utility>
#include <QMutex>
#include <QMutexLocker>
#include <QThread>
#include <QRunnable>
#include <QScopedValueRollback>

namespace Systalia::Gfx::V2 {

struct ValoBackdropProviderV2::SharedBlurEntry {
    std::unique_ptr<ValoGpuBlurPipelineV2> pipeline = std::make_unique<ValoGpuBlurPipelineV2>();
    QRhiTexture *lastSourceTexture = nullptr;
    QRhiTexture *outputTexture = nullptr;
    QMetaObject::Connection afterRenderingConn;
    bool executedInCurrentFrame = false;

    ~SharedBlurEntry() {
        if (afterRenderingConn) {
            QObject::disconnect(afterRenderingConn);
        }
    }
};

namespace {

struct SharedBlurKey {
    QRhi *rhi = nullptr;
    const QQuickItem *source = nullptr;
    int profile = 0;
    QSize sourceSize;

    bool operator==(const SharedBlurKey &other) const noexcept = default;
};

size_t qHash(const SharedBlurKey &key, size_t seed = 0) noexcept {
    return qHashMulti(seed, key.rhi, key.source, key.profile,
                      key.sourceSize.width(), key.sourceSize.height());
}

QMutex &sharedBlurCacheMutex() {
    static QMutex s_mutex;
    return s_mutex;
}

QHash<SharedBlurKey, std::weak_ptr<ValoBackdropProviderV2::SharedBlurEntry>> &sharedBlurCache() {
    static QHash<SharedBlurKey, std::weak_ptr<ValoBackdropProviderV2::SharedBlurEntry>> s_cache;
    return s_cache;
}

std::shared_ptr<ValoBackdropProviderV2::SharedBlurEntry> acquireSharedBlurEntry(
    QRhi *rhi, QQuickItem *source, int profile, const QSize &sourceSize, QQuickWindow *window)
{
    const SharedBlurKey key{rhi, source, profile, sourceSize};
    QMutexLocker lock(&sharedBlurCacheMutex());
    auto &cache = sharedBlurCache();

    // Prune expired weak entries opportunistically.
    for (auto it = cache.begin(); it != cache.end();) {
        if (it.value().expired()) {
            it = cache.erase(it);
        } else {
            ++it;
        }
    }

    if (auto existing = cache.value(key).lock()) {
        return existing;
    }

    auto created = std::make_shared<ValoBackdropProviderV2::SharedBlurEntry>();
    if (window) {
        std::weak_ptr<ValoBackdropProviderV2::SharedBlurEntry> weak(created);
        created->afterRenderingConn = QObject::connect(
            window, &QQuickWindow::afterRendering, window,
            [weak]() {
                if (auto locked = weak.lock()) {
                    locked->executedInCurrentFrame = false;
                }
            },
            Qt::DirectConnection);
    }
    cache.insert(key, created);
    return created;
}

class ValoRhiTextureWrapper : public QSGTexture {
public:
    explicit ValoRhiTextureWrapper(QRhiTexture *tex) : m_tex(tex) {}
    ~ValoRhiTextureWrapper() override = default;

    void setTexture(QRhiTexture *tex) { m_tex = tex; }
    QRhiTexture *rhiTexture() const override { return m_tex; }
    QSize textureSize() const override { return m_tex ? m_tex->pixelSize() : QSize(); }
    bool hasAlphaChannel() const override { return true; }
    bool hasMipmaps() const override { return false; }
    qint64 comparisonKey() const override { return reinterpret_cast<qint64>(m_tex); }

private:
    QRhiTexture *m_tex = nullptr;
};
} // namespace

std::size_t ValoBackdropProviderV2::activeSharedPipelines() {
    QMutexLocker lock(&sharedBlurCacheMutex());
    std::size_t count = 0;
    auto &cache = sharedBlurCache();
    for (auto it = cache.begin(); it != cache.end();) {
        if (it.value().expired()) {
            it = cache.erase(it);
        } else {
            ++count;
            ++it;
        }
    }
    return count;
}

ValoBackdropProviderV2::ValoBackdropProviderV2(QObject *parent)
    : QObject(parent)
{
}

ValoBackdropProviderV2::~ValoBackdropProviderV2() {
    releaseResources();
}

void ValoBackdropProviderV2::setUpstreamBlurProvider(ValoBackdropProviderV2 *provider) {
    if (provider == this) {
        qWarning("[SGE-BACKDROP-V2] Self dependency rejected.");
        return;
    }
    if (m_upstreamBlurProvider == provider) return;
    m_upstreamBlurProvider = provider;
    setDirty(true);
    emit upstreamBlurProviderChanged();
    emit textureChanged();
}

void ValoBackdropProviderV2::setSource(QQuickItem *source) {
    // Blindagem contra recursão: um item nunca pode ser seu próprio provedor de backdrop
    if (source && source == m_consumerItem) {
        qWarning("[SGE-BACKDROP-V2] Tentativa de feedback recursivo bloqueada (source == consumer).");
        return;
    }

    if (m_source != source) {
        if (m_connectedProvider) {
            disconnect(m_connectedProvider, &QSGTextureProvider::textureChanged,
                       this, &ValoBackdropProviderV2::onSourceTextureChanged);
            m_connectedProvider = nullptr;
        }

        m_source = source;
        setDirty(true);
        emit sourceChanged();
        emit textureChanged();
    }
}

void ValoBackdropProviderV2::setDirty(bool dirty) noexcept {
    if (m_isDirty != dirty) {
        m_isDirty = dirty;
        emit dirtyChanged();
    }
}

bool ValoBackdropProviderV2::hasTexture() const noexcept {
    if (m_source && m_source->isTextureProvider()) {
        return true;
    }
    return (m_fallbackTexture != nullptr);
}

void ValoBackdropProviderV2::onSourceTextureChanged() {
    setDirty(true);
    emit textureChanged();
}

void ValoBackdropProviderV2::attachToWindow(QQuickWindow *window) {
    if (!window || m_resourceWindow == window) {
        return;
    }
    if (m_resourceWindow) {
        disconnect(m_resourceWindow, &QQuickWindow::beforeRendering,
                   this, &ValoBackdropProviderV2::onBeforeRendering);
        disconnect(m_resourceWindow, &QQuickWindow::sceneGraphInvalidated,
                   this, &ValoBackdropProviderV2::releaseResources);
        disconnect(m_resourceWindow, &QObject::destroyed, this, nullptr);
    }
    m_resourceWindow = window;
    m_renderThread = QThread::currentThread(); // attach is called during SG synchronization
    if (m_resourceWindow) {
        connect(m_resourceWindow, &QQuickWindow::beforeRendering,
                this, &ValoBackdropProviderV2::onBeforeRendering,
                Qt::DirectConnection);
        connect(m_resourceWindow, &QQuickWindow::sceneGraphInvalidated,
                this, &ValoBackdropProviderV2::releaseResources,
                Qt::DirectConnection);
        connect(m_resourceWindow, &QObject::destroyed,
                this, [this]() {
                    m_resourceWindow = nullptr;
                });
    }
}

QSGTexture *ValoBackdropProviderV2::texture(QQuickWindow *window) {
    if (!window) {
        return nullptr;
    }
    attachToWindow(window);

    // 1. Amostragem de item upstream (ex: Wallpaper / ShaderEffectSource)
    if (m_source && m_source->isTextureProvider()) {
        QSGTextureProvider *provider = m_source->textureProvider();
        if (provider) {
            if (m_connectedProvider != provider) {
                if (m_connectedProvider) {
                    disconnect(m_connectedProvider, &QSGTextureProvider::textureChanged,
                               this, &ValoBackdropProviderV2::onSourceTextureChanged);
                }
                m_connectedProvider = provider;
                connect(provider, &QSGTextureProvider::textureChanged,
                        this, &ValoBackdropProviderV2::onSourceTextureChanged, Qt::UniqueConnection);
            }
            QSGTexture *tex = provider->texture();
            if (tex) {
                static bool s_loggedReal = false;
                if (!s_loggedReal) {
                    s_loggedReal = true;
                    qWarning("[SGE-BACKDROP-V2] REAL TEXTURE ATIVA: size=%dx%d, rhiTex=%p, rhi=%p",
                             tex->textureSize().width(), tex->textureSize().height(),
                             static_cast<void*>(tex->rhiTexture()),
                             static_cast<void*>(window ? window->rhi() : nullptr));
                }
                if (m_fallbackTexture) {
                    qWarning("[SGE-BACKDROP-V2] Transição: textura real do provedor obtida (%dx%d), descartando fallback sintético.",
                             tex->textureSize().width(), tex->textureSize().height());
                    delete std::exchange(m_fallbackTexture, nullptr);
                    // Preserve the wrapper identity while materials may still reference it.
                    setDirty(true);
                }
                return tex;
            } else {
                qWarning("[SGE-BACKDROP-V2] Provedor de textura conectado mas provider->texture() é nulo.");
            }
        }
    }

    // 2. Fallback / Teste Isolado: Textura sintética calibrada com DPR da janela
    qWarning("[SGE-BACKDROP-V2] ATENÇÃO: Recorrendo ao fallback sintético createSyntheticBackdrop (source=%p)", static_cast<void*>(m_source.data()));
    if (!m_fallbackTexture || m_isDirty) {
        delete std::exchange(m_fallbackTexture, nullptr);

        const QSize logicalSize(std::max(window->width(), 100), std::max(window->height(), 100));
        const qreal dpr = std::max<qreal>(1.0, window->effectiveDevicePixelRatio());
        const QImage synthetic = createSyntheticBackdrop(logicalSize, dpr);
        m_fallbackTexture = window->createTextureFromImage(synthetic, QQuickWindow::TextureIsOpaque);
        if (m_fallbackTexture) {
            m_fallbackTexture->setFiltering(QSGTexture::Linear);
            m_fallbackTexture->setHorizontalWrapMode(QSGTexture::ClampToEdge);
            m_fallbackTexture->setVerticalWrapMode(QSGTexture::ClampToEdge);
        }
        setDirty(false);
    }

    return m_fallbackTexture;
}

QImage ValoBackdropProviderV2::createSyntheticBackdrop(const QSize &size, qreal dpr) {
    const qreal safeDpr = std::max<qreal>(1.0, dpr);
    const QSize pixelSize(std::max(1, qRound(size.width() * safeDpr)),
                          std::max(1, qRound(size.height() * safeDpr)));
    QImage img(pixelSize, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(safeDpr);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);

    // Gradiente oceânico profundo VALO (#010C1A -> #052445)
    QLinearGradient bg(0, 0, size.width(), size.height());
    bg.setColorAt(0.0, QColor(1, 12, 26));
    bg.setColorAt(0.5, QColor(3, 24, 48));
    bg.setColorAt(1.0, QColor(5, 36, 69));
    p.fillRect(QRect(QPoint(0, 0), size), bg);

    // Grade de linhas e alvos geométricos para medição de refração óptica
    p.setPen(QPen(QColor(0, 239, 255, 60), 1.0));
    constexpr int step = 40;
    for (int x = 0; x < size.width(); x += step) {
        p.drawLine(x, 0, x, size.height());
    }
    for (int y = 0; y < size.height(); y += step) {
        p.drawLine(0, y, size.width(), y);
    }

    // Círculos concêntricos de teste no centro para validação visual de curvatura refrativa
    const QPointF center(size.width() * 0.5, size.height() * 0.5);
    p.setPen(QPen(QColor(248, 196, 123, 90), 1.5));
    p.drawEllipse(center, 60, 60);
    p.setPen(QPen(QColor(158, 119, 255, 90), 1.5));
    p.drawEllipse(center, 120, 120);

    p.end();
    return img;
}

void ValoBackdropProviderV2::setBlurProfile(BlurProfile profile) {
    if (m_blurProfile != profile) {
        m_blurProfile = profile;
        setDirty(true);
        emit blurProfileChanged();
        emit textureChanged();
        if (m_resourceWindow) {
            m_resourceWindow->update();
        }
    }
}

void ValoBackdropProviderV2::onBeforeRendering() {
    if (!m_resourceWindow) return;
    QRhi *rhi = m_resourceWindow->rhi();
    if (!rhi) return;
    if (m_preparing) {
        qWarning("[SGE-BACKDROP-V2] Recursive blur dependency rejected.");
        m_status = 3;
        return;
    }
    QScopedValueRollback preparing(m_preparing, true);
    if (m_renderUpstream) {
        if (m_renderUpstream->m_preparing || m_renderUpstream->m_resourceWindow != m_resourceWindow) {
            qWarning("[SGE-BACKDROP-V2] Invalid blur dependency rejected (cycle or different window).");
            m_status = 3;
            return;
        }
        // A captured rear material must rebuild its profile BEFORE its old output
        // is referenced by this frame's layer commands. Signal connection order
        // alone is not a dependency order after windows exchange Z.
        m_renderUpstream->onBeforeRendering();
    }

    // Resolve only the synchronized provider here. texture() may retire a fallback
    // handed to this frame's material, so ownership transitions belong to sync.
    QSGTexture *srcTex = m_connectedProvider ? m_connectedProvider->texture() : m_fallbackTexture;
    if (!srcTex) return;

    bool sourceUpdated = false;
    if (auto *dynTex = qobject_cast<QSGDynamicTexture *>(srcTex))
        sourceUpdated = dynTex->updateTexture();

    const QSize srcSize = srcTex->textureSize();
    if (!srcSize.isValid() || srcSize.isEmpty()) return;

    QRhiTexture *rhiSrc = srcTex->rhiTexture();
    static int s_beforeRenderingCount = 0;
    if (s_beforeRenderingCount < 5) {
        s_beforeRenderingCount++;
        qWarning("[SGE-BACKDROP-V2] onBeforeRendering frame=%d: srcTex=%p, rhiSrc=%p, srcSize=%dx%d",
                 s_beforeRenderingCount, static_cast<void*>(srcTex), static_cast<void*>(rhiSrc),
                 srcSize.width(), srcSize.height());
    }
    if (!rhiSrc) return;
    if (m_renderProfile == BlurProfile::Performance) {
        const bool changed = sourceUpdated || rhiSrc != m_lastSourceTexture || srcSize != m_lastSourceSize;
        m_lastSourceTexture = rhiSrc;
        m_lastSourceSize = srcSize;
        m_status = 0;
        m_executedPasses = 0; // Producer capture is required; Dual-Kawase is bypassed.
        m_isDirty = false;
        if (changed) { emit textureChanged(); m_resourceWindow->update(); }
        return;
    }
    if (sourceUpdated || rhiSrc != m_lastSourceTexture || srcSize != m_lastSourceSize)
        setDirty(true);
    if (m_qsgBlurredTexture && !m_isDirty) return;

    QRhiCommandBuffer *cb = nullptr;
    QRhiSwapChain *swapchain = m_resourceWindow->swapChain();
    if (swapchain) {
        cb = swapchain->currentFrameCommandBuffer();
    }
    if (!cb) {
        cb = static_cast<QRhiCommandBuffer *>(
            m_resourceWindow->rendererInterface()->getResource(m_resourceWindow, QSGRendererInterface::RhiRedirectCommandBuffer));
    }
    if (!cb) return;

    // Only rebuild after a valid frame command buffer is available. On allocation
    // failure the persistent wrapper must not retain a deleted pyramid texture.
    if (m_qsgBlurredTexture)
        static_cast<ValoRhiTextureWrapper *>(m_qsgBlurredTexture)->setTexture(rhiSrc);

    QRhiTexture *outRhi = nullptr;
    if (m_source) {
        m_sharedBlur = acquireSharedBlurEntry(
            rhi, m_source.data(), static_cast<int>(m_renderProfile), srcSize, m_resourceWindow);
        if (m_sharedBlur->executedInCurrentFrame
            && m_sharedBlur->lastSourceTexture == rhiSrc
            && m_sharedBlur->outputTexture != nullptr) {
            ++m_sharedCacheHits;
            outRhi = m_sharedBlur->outputTexture;
        } else {
            if (!m_sharedBlur->pipeline->prepare(rhi, srcSize, m_renderProfile)) {
                m_status = 3;
                m_executedPasses = 0;
                qWarning("[SGE-BLUR-V2] GPU blur unavailable: retaining an explicitly unfiltered source fallback.");
                return;
            }
            m_sharedBlur->pipeline->execute(cb, rhiSrc, m_renderProfile);
            outRhi = m_sharedBlur->pipeline->blurredTexture();
            m_sharedBlur->outputTexture = outRhi;
            m_sharedBlur->lastSourceTexture = rhiSrc;
            m_sharedBlur->executedInCurrentFrame = true;
        }
    } else {
        m_sharedBlur.reset();
        if (!m_gpuBlurPipeline) {
            m_gpuBlurPipeline = std::make_unique<ValoGpuBlurPipelineV2>();
        }
        if (!m_gpuBlurPipeline->prepare(rhi, srcSize, m_renderProfile)) {
            m_status = 3;
            m_executedPasses = 0;
            qWarning("[SGE-BLUR-V2] GPU blur unavailable: retaining an explicitly unfiltered source fallback.");
            return;
        }
        m_gpuBlurPipeline->execute(cb, rhiSrc, m_renderProfile);
        outRhi = m_gpuBlurPipeline->blurredTexture();
    }
    static int s_blurLogCount = 0;
    if (s_blurLogCount < 5) {
        s_blurLogCount++;
        qWarning("[SGE-BACKDROP-V2] Blur GPU executado com sucesso! outRhi=%p, format=%d, size=%dx%d",
                 static_cast<void*>(outRhi),
                 outRhi ? outRhi->format() : 0,
                 outRhi ? outRhi->pixelSize().width() : 0,
                 outRhi ? outRhi->pixelSize().height() : 0);
    }
    if (outRhi) {
        if (!m_qsgBlurredTexture) {
            auto *wrapper = new ValoRhiTextureWrapper(outRhi);
            wrapper->setFiltering(QSGTexture::Linear);
            wrapper->setHorizontalWrapMode(QSGTexture::ClampToEdge);
            wrapper->setVerticalWrapMode(QSGTexture::ClampToEdge);
            m_qsgBlurredTexture = wrapper;
            // Queue consumer updatePaintNode even when optical animation is paused.
            emit textureChanged();
            m_resourceWindow->update();
        } else {
            // updatePaintNode already handed this wrapper to a material this frame.
            // Never delete it in beforeRendering when profile/size rebuilds the pyramid.
            static_cast<ValoRhiTextureWrapper *>(m_qsgBlurredTexture)->setTexture(outRhi);
        }
    }
    m_status = outRhi ? 2 : 3;
    m_executedPasses = outRhi ? 2 * ValoBlurPipelineV2::passCountForProfile(m_renderProfile) : 0;
    m_lastSourceTexture = rhiSrc;
    m_lastSourceSize = srcSize;
    m_isDirty = false;
}

QSGTexture *ValoBackdropProviderV2::blurredTexture(QQuickWindow *window) {
    if (!window) return nullptr;
    attachToWindow(window);
    // Synchronization blocks the GUI thread: snapshot configuration for this frame.
    m_renderUpstream = m_upstreamBlurProvider;
    if (m_renderProfile != m_blurProfile) {
        m_renderProfile = m_blurProfile;
        m_status = m_renderProfile == BlurProfile::Performance ? 0 : 1;
        m_executedPasses = 0;
        setDirty(true);
    }

    QSGTexture *srcTex = texture(window);
    if (!srcTex || m_blurProfile == BlurProfile::Performance) {
        m_status = m_blurProfile == BlurProfile::Performance ? 0 : 1;
        m_executedPasses = 0;
        return srcTex;
    }

    // Durante syncSceneGraph (updatePaintNode), apenas retorna a textura processada
    // NENHUM comando GPU é emitido nesta fase para preservar o pipeline Vulkan/OpenGL.
    return m_qsgBlurredTexture ? m_qsgBlurredTexture : srcTex;
}

void ValoBackdropProviderV2::releaseResources() {
    QQuickWindow *resourceWindow = m_resourceWindow;
    if (m_connectedProvider) {
        disconnect(m_connectedProvider, &QSGTextureProvider::textureChanged,
                   this, &ValoBackdropProviderV2::onSourceTextureChanged);
        m_connectedProvider = nullptr;
    }
    if (m_resourceWindow) {
        disconnect(m_resourceWindow, &QQuickWindow::beforeRendering,
                   this, &ValoBackdropProviderV2::onBeforeRendering);
        disconnect(m_resourceWindow, &QQuickWindow::sceneGraphInvalidated,
                   this, &ValoBackdropProviderV2::releaseResources);
        disconnect(m_resourceWindow, &QObject::destroyed, this, nullptr);
        m_resourceWindow = nullptr;
    }
    auto *wrapper = std::exchange(m_qsgBlurredTexture, nullptr);
    auto *fallback = std::exchange(m_fallbackTexture, nullptr);
    auto pipeline = std::move(m_gpuBlurPipeline);
    auto sharedBlur = std::move(m_sharedBlur);
    // A QML provider may be destroyed on the GUI thread with a live scene graph.
    // QRhi/QSG resources must be disposed on the owning render thread.
    if (resourceWindow && m_renderThread != QThread::currentThread()) {
        resourceWindow->scheduleRenderJob(QRunnable::create(
            [wrapper, fallback, pipeline = std::move(pipeline), sharedBlur = std::move(sharedBlur)]() mutable {
                delete wrapper;
                delete fallback;
                pipeline.reset();
                sharedBlur.reset();
            }), QQuickWindow::AfterRenderingStage);
        resourceWindow->update();
    } else {
        delete wrapper;
        delete fallback;
        pipeline.reset();
        sharedBlur.reset();
    }
    m_renderThread = nullptr;
    m_renderUpstream = nullptr;
    m_lastSourceTexture = nullptr;
    m_lastSourceSize = {};
    m_status = 1;
    m_executedPasses = 0;
    m_isDirty = true;
}

} // namespace Systalia::Gfx::V2
