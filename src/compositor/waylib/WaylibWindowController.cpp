#include "WaylibWindowController.hpp"

#include <QtMath>
#include <algorithm>

namespace Systalia::Compositor::WaylibBackend {

WaylibWindowController::WaylibWindowController(QObject *parent)
    : QObject(parent) {}

void WaylibWindowController::setClientInitiatedResizing(bool value) {
    if (m_clientInitiatedResizing != value) {
        m_clientInitiatedResizing = value;
        Q_EMIT clientInitiatedResizingChanged();
    }
}

void WaylibWindowController::beginResize(int edges,
                                         const QPointF &origin,
                                         const QRectF &startRect,
                                         int frameMargin,
                                         int titleBarHeight) {
    if (edges == 0) {
        return;
    }
    m_resizeEdges = edges;
    m_resizeOrigin = origin;
    m_resizeStartRect = startRect;
    m_fixedRight = startRect.x() + startRect.width();
    m_fixedBottom = startRect.y() + startRect.height();

    const QSize nextClientSize(
        std::max(240, qRound(startRect.width() - 2 * frameMargin)),
        std::max(160, qRound(startRect.height() - titleBarHeight - 2 * frameMargin)));
    if (m_requestedClientSize != nextClientSize) {
        m_requestedClientSize = nextClientSize;
        Q_EMIT requestedClientSizeChanged();
    }
    m_resizing = true;
    Q_EMIT resizingChanged();
}

QRectF WaylibWindowController::updateResize(const QPointF &currentPoint,
                                            const QSizeF &minClientSize,
                                            const QSizeF &maxClientSize,
                                            int frameMargin,
                                            int titleBarHeight) {
    if (!m_resizing) {
        return m_resizeStartRect;
    }

    const qreal dx = currentPoint.x() - m_resizeOrigin.x();
    const qreal dy = currentPoint.y() - m_resizeOrigin.y();

    const qreal minClientW = std::max<qreal>(240.0, minClientSize.width());
    const qreal minClientH = std::max<qreal>(160.0, minClientSize.height());
    const qreal maxClientW = (maxClientSize.width() > 0.0) ? std::max(minClientW, maxClientSize.width()) : 0.0;
    const qreal maxClientH = (maxClientSize.height() > 0.0) ? std::max(minClientH, maxClientSize.height()) : 0.0;

    const qreal minFrameW = minClientW + 2.0 * frameMargin;
    const qreal minFrameH = minClientH + titleBarHeight + 2.0 * frameMargin;
    const qreal maxFrameW = (maxClientW > 0.0) ? (maxClientW + 2.0 * frameMargin) : 100000.0;
    const qreal maxFrameH = (maxClientH > 0.0) ? (maxClientH + titleBarHeight + 2.0 * frameMargin) : 100000.0;

    qreal nextW = m_resizeStartRect.width();
    qreal nextH = m_resizeStartRect.height();
    if (m_resizeEdges & Qt::LeftEdge) {
        nextW = m_resizeStartRect.width() - dx;
    } else if (m_resizeEdges & Qt::RightEdge) {
        nextW = m_resizeStartRect.width() + dx;
    }
    if (m_resizeEdges & Qt::TopEdge) {
        nextH = m_resizeStartRect.height() - dy;
    } else if (m_resizeEdges & Qt::BottomEdge) {
        nextH = m_resizeStartRect.height() + dy;
    }

    nextW = std::clamp<qreal>(qRound(nextW), minFrameW, maxFrameW);
    nextH = std::clamp<qreal>(qRound(nextH), minFrameH, maxFrameH);

    qreal nextX = m_resizeStartRect.x();
    qreal nextY = m_resizeStartRect.y();
    if (m_resizeEdges & Qt::LeftEdge) {
        nextX = m_fixedRight - nextW;
    }
    if (m_resizeEdges & Qt::TopEdge) {
        nextY = m_fixedBottom - nextH;
    }

    const QSize clientSz(
        std::max<int>(qRound(minClientW), qRound(nextW - 2.0 * frameMargin)),
        std::max<int>(qRound(minClientH), qRound(nextH - titleBarHeight - 2.0 * frameMargin)));
    if (m_requestedClientSize != clientSz) {
        m_requestedClientSize = clientSz;
        Q_EMIT requestedClientSizeChanged();
    }

    return QRectF(nextX, nextY, nextW, nextH);
}

QSize WaylibWindowController::finishResize() {
    const QSize finalSize = m_requestedClientSize;
    if (m_resizing || m_clientInitiatedResizing) {
        m_resizing = false;
        setClientInitiatedResizing(false);
        m_resizeEdges = 0;
        Q_EMIT resizingChanged();
    }
    return finalSize;
}

QRectF WaylibWindowController::computeMaximizedBounds(qreal desktopWidth,
                                                      qreal desktopHeight,
                                                      qreal topMargin,
                                                      qreal sideMargin,
                                                      qreal bottomMargin) {
    return QRectF(sideMargin,
                  topMargin,
                  std::max<qreal>(320.0, desktopWidth - 2.0 * sideMargin),
                  std::max<qreal>(220.0, desktopHeight - topMargin - bottomMargin));
}

QRectF WaylibWindowController::maximizedBounds(qreal desktopWidth,
                                               qreal desktopHeight,
                                               qreal topMargin,
                                               qreal sideMargin,
                                               qreal bottomMargin) const {
    return computeMaximizedBounds(desktopWidth, desktopHeight, topMargin, sideMargin, bottomMargin);
}

QSize WaylibWindowController::maximizedClientSize(qreal desktopWidth,
                                                  qreal desktopHeight,
                                                  int frameMargin,
                                                  int titleBarHeight) const {
    const QRectF bounds = computeMaximizedBounds(desktopWidth, desktopHeight);
    return QSize(
        std::max(240, qRound(bounds.width() - 2.0 * frameMargin)),
        std::max(160, qRound(bounds.height() - titleBarHeight - 2.0 * frameMargin)));
}

QPointF WaylibWindowController::clampFloatingPosition(const QPointF &proposedPos,
                                                      const QSizeF &windowSize,
                                                      const QSizeF &desktopSize,
                                                      const QPointF &layerOrigin,
                                                      qreal titleBarHeight) const {
    const qreal visibleKeepW = std::min<qreal>(120.0, windowSize.width() * 0.3);
    const qreal minX = -layerOrigin.x() - windowSize.width() + visibleKeepW;
    const qreal maxX = desktopSize.width() - layerOrigin.x() - visibleKeepW;
    const qreal minY = -layerOrigin.y();
    const qreal maxY = desktopSize.height() - layerOrigin.y() - std::max<qreal>(36.0, titleBarHeight);
    return QPointF(std::clamp(proposedPos.x(), minX, maxX),
                   std::clamp(proposedPos.y(), minY, maxY));
}

QString WaylibWindowController::cursorKeyForEdges(int edges) const {
    const bool hasLeft = (edges & Qt::LeftEdge) != 0;
    const bool hasRight = (edges & Qt::RightEdge) != 0;
    const bool hasTop = (edges & Qt::TopEdge) != 0;
    const bool hasBottom = (edges & Qt::BottomEdge) != 0;
    if ((hasLeft && hasTop) || (hasRight && hasBottom)) {
        return QStringLiteral("resize-nwse");
    }
    if ((hasRight && hasTop) || (hasLeft && hasBottom)) {
        return QStringLiteral("resize-nesw");
    }
    if (hasLeft || hasRight) {
        return QStringLiteral("resize-ew");
    }
    if (hasTop || hasBottom) {
        return QStringLiteral("resize-ns");
    }
    return QStringLiteral("default");
}

} // namespace Systalia::Compositor::WaylibBackend
