#pragma once

#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Systalia::Compositor::WaylibBackend {

class WaylibWindowController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool resizing READ isResizing NOTIFY resizingChanged)
    Q_PROPERTY(bool clientInitiatedResizing READ isClientInitiatedResizing WRITE setClientInitiatedResizing NOTIFY clientInitiatedResizingChanged)
    Q_PROPERTY(int resizeEdges READ resizeEdges NOTIFY resizingChanged)
    Q_PROPERTY(QSize requestedClientSize READ requestedClientSize NOTIFY requestedClientSizeChanged)

public:
    explicit WaylibWindowController(QObject *parent = nullptr);
    ~WaylibWindowController() override = default;

    [[nodiscard]] bool isResizing() const noexcept { return m_resizing; }
    [[nodiscard]] bool isClientInitiatedResizing() const noexcept { return m_clientInitiatedResizing; }
    void setClientInitiatedResizing(bool value);
    [[nodiscard]] int resizeEdges() const noexcept { return m_resizeEdges; }
    [[nodiscard]] QSize requestedClientSize() const noexcept { return m_requestedClientSize; }

    Q_INVOKABLE void beginResize(int edges,
                                 const QPointF &origin,
                                 const QRectF &startRect,
                                 int frameMargin,
                                 int titleBarHeight);

    Q_INVOKABLE QRectF updateResize(const QPointF &currentPoint,
                                    const QSizeF &minClientSize,
                                    const QSizeF &maxClientSize,
                                    int frameMargin,
                                    int titleBarHeight);

    Q_INVOKABLE QSize finishResize();

    Q_INVOKABLE QRectF maximizedBounds(qreal desktopWidth,
                                       qreal desktopHeight,
                                       qreal topMargin = 60.0,
                                       qreal sideMargin = 8.0,
                                       qreal bottomMargin = 8.0) const;

    Q_INVOKABLE QSize maximizedClientSize(qreal desktopWidth,
                                          qreal desktopHeight,
                                          int frameMargin,
                                          int titleBarHeight) const;

    Q_INVOKABLE QPointF clampFloatingPosition(const QPointF &proposedPos,
                                              const QSizeF &windowSize,
                                              const QSizeF &desktopSize,
                                              const QPointF &layerOrigin,
                                              qreal titleBarHeight) const;

    Q_INVOKABLE QString cursorKeyForEdges(int edges) const;

    static QRectF computeMaximizedBounds(qreal desktopWidth,
                                         qreal desktopHeight,
                                         qreal topMargin = 60.0,
                                         qreal sideMargin = 8.0,
                                         qreal bottomMargin = 8.0);

Q_SIGNALS:
    void resizingChanged();
    void clientInitiatedResizingChanged();
    void requestedClientSizeChanged();

private:
    bool m_resizing = false;
    bool m_clientInitiatedResizing = false;
    int m_resizeEdges = 0;
    QPointF m_resizeOrigin;
    QRectF m_resizeStartRect;
    qreal m_fixedRight = 0.0;
    qreal m_fixedBottom = 0.0;
    QSize m_requestedClientSize;
};

} // namespace Systalia::Compositor::WaylibBackend
