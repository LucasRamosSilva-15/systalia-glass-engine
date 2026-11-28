#pragma once

#include <wglobal.h>
#include <woutput.h>
#include <wqmlcreator.h>
#include <wquickoutputlayout.h>

#include <QAbstractListModel>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QVariantList>

#include <wayland-server-core.h>

WAYLIB_SERVER_BEGIN_NAMESPACE
class WBackend;
class WOutput;
class WOutputRenderWindow;
class WOutputViewport;
class WQuickOutputLayout;
class WServer;
WAYLIB_SERVER_END_NAMESPACE

class QQmlEngine;

namespace Systalia::Compositor::WaylibBackend {

class WaylibOutputListModel final : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        OutputRole = Qt::UserRole + 1,
        NameRole,
        WidthRole,
        HeightRole,
        ScaleRole,
        XRole,
        YRole,
        IsPrimaryRole
    };

    struct Entry {
        QPointer<WAYLIB_SERVER_NAMESPACE::WOutput> output;
        QString name;
        int width = 0;
        int height = 0;
        qreal scale = 1.0;
        int x = 0;
        int y = 0;
        bool isPrimary = false;
    };

    explicit WaylibOutputListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setEntries(const QList<Entry> &entries);
    void clear();

private:
    QList<Entry> m_entries;
};

class WaylibOutputAdapter final : public QObject {
    Q_OBJECT
    Q_PROPERTY(WAYLIB_SERVER_NAMESPACE::WQmlCreator *outputCreator READ outputCreator CONSTANT)
    Q_PROPERTY(WAYLIB_SERVER_NAMESPACE::WQuickOutputLayout *outputLayout READ outputLayout CONSTANT)
    Q_PROPERTY(QAbstractItemModel *outputModel READ outputModel CONSTANT)
    Q_PROPERTY(int outputCount READ outputCount NOTIFY outputsChanged)
    Q_PROPERTY(QSize primaryOutputSize READ primaryOutputSize NOTIFY primaryOutputSizeChanged)
    Q_PROPERTY(qreal primaryOutputScale READ primaryOutputScale NOTIFY primaryOutputScaleChanged)
    Q_PROPERTY(WAYLIB_SERVER_NAMESPACE::WOutput *primaryOutput READ primaryOutput NOTIFY primaryOutputChanged)

public:
    explicit WaylibOutputAdapter(WAYLIB_SERVER_NAMESPACE::WServer *server, QObject *parent = nullptr);
    ~WaylibOutputAdapter() override;

    void attachBackend(WAYLIB_SERVER_NAMESPACE::WBackend *backend,
                       WAYLIB_SERVER_NAMESPACE::WOutputRenderWindow *window,
                       QQmlEngine *qmlEngine);
    void reset();

    [[nodiscard]] WAYLIB_SERVER_NAMESPACE::WQmlCreator *outputCreator() const noexcept {
        return m_outputCreator;
    }
    [[nodiscard]] WAYLIB_SERVER_NAMESPACE::WQuickOutputLayout *outputLayout() const noexcept {
        return m_outputLayout;
    }
    [[nodiscard]] QAbstractItemModel *outputModel() const noexcept {
        return m_outputModel;
    }
    [[nodiscard]] int outputCount() const noexcept { return m_outputs.size(); }
    [[nodiscard]] QSize primaryOutputSize() const noexcept { return m_primaryOutputSize; }
    [[nodiscard]] qreal primaryOutputScale() const noexcept { return m_primaryOutputScale; }
    [[nodiscard]] WAYLIB_SERVER_NAMESPACE::WOutput *primaryOutput() const noexcept {
        for (const auto &out : m_outputs) {
            if (out) {
                return out.data();
            }
        }
        return nullptr;
    }

    Q_INVOKABLE qreal outputScale(WAYLIB_SERVER_NAMESPACE::WOutput *output) const;
    Q_INVOKABLE bool requestOutputResize(int width, int height);
    Q_INVOKABLE QVariantList outputsSnapshot() const;

Q_SIGNALS:
    void outputAdded(const QString &name, const QSize &size);
    void outputReady(WAYLIB_SERVER_NAMESPACE::WOutput *output);
    void outputRemoved(const QString &name);
    void outputCountChanged();
    void outputsChanged();
    void primaryOutputChanged();
    void primaryOutputSizeChanged(const QSize &size);
    void primaryOutputScaleChanged(qreal scale);

private:
    struct RequestStateListener {
        wl_listener listener{};
        QPointer<WaylibOutputAdapter> adapter;
        QPointer<WAYLIB_SERVER_NAMESPACE::WOutput> output;
    };

    void onOutputAdded(WAYLIB_SERVER_NAMESPACE::WOutput *output, QQmlEngine *qmlEngine);
    void onOutputRemoved(WAYLIB_SERVER_NAMESPACE::WOutput *output);
    void onViewportInitialized(WAYLIB_SERVER_NAMESPACE::WOutputViewport *viewport);
    void installRequestStateListener(WAYLIB_SERVER_NAMESPACE::WOutput *output);
    void removeRequestStateListener(WAYLIB_SERVER_NAMESPACE::WOutput *output);
    void syncPrimaryOutputSize();
    void syncOutputLayoutAndModel();

    static void handleWlrRequestState(wl_listener *listener, void *data);

    WAYLIB_SERVER_NAMESPACE::WQmlCreator *m_outputCreator = nullptr;
    WAYLIB_SERVER_NAMESPACE::WQuickOutputLayout *m_outputLayout = nullptr;
    WaylibOutputListModel *m_outputModel = nullptr;
    QPointer<WAYLIB_SERVER_NAMESPACE::WOutputRenderWindow> m_window;
    QPointer<WAYLIB_SERVER_NAMESPACE::WBackend> m_backend;
    QList<QPointer<WAYLIB_SERVER_NAMESPACE::WOutput>> m_outputs;
    QHash<WAYLIB_SERVER_NAMESPACE::WOutput *, RequestStateListener *> m_requestListeners;
    QSize m_primaryOutputSize;
    qreal m_primaryOutputScale = 1.0;
    bool m_windowConnected = false;
};

} // namespace Systalia::Compositor::WaylibBackend
