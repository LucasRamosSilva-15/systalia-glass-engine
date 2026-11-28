#pragma once

#include <wglobal.h>
#include <wseat.h>
#include <wtoplevelsurface.h>
#include <wxdgpopupsurface.h>
#include <wxdgtoplevelsurface.h>
#include <wxwaylandsurface.h>

#include <QAbstractListModel>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QVariantList>

WAYLIB_SERVER_BEGIN_NAMESPACE
class WOutput;
class WServer;
class WSurface;
class WXdgShell;
class WXWayland;
WAYLIB_SERVER_END_NAMESPACE

namespace Systalia::Compositor::WaylibBackend {

class WaylibOutputAdapter;

class WaylibSurfaceListModel final : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        SurfaceRole = Qt::UserRole + 1,
        ShellSurfaceRole,
        TitleRole,
        AppIdRole,
        ActivatedRole,
        MinimizedRole,
        MaximizedRole,
        SurfaceIdRole,
        ZOrderRole,
        WorkspaceIndexRole,
        IsXWaylandRole
    };

    struct Entry {
        quint64 surfaceId = 0;
        QPointer<WAYLIB_SERVER_NAMESPACE::WToplevelSurface> shellSurface;
        int zOrder = 1;
        int workspaceIndex = 0;
        bool minimized = false;
        bool maximized = false;
        bool activated = false;
        bool isXWayland = false;
    };

    explicit WaylibSurfaceListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int indexOf(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface) const;
    Entry *entryAt(int row);
    const Entry *entryAt(int row) const;
    const QList<Entry> &entries() const noexcept { return m_entries; }

    void appendEntry(const Entry &entry);
    void removeRowAt(int row);
    void notifyRowChanged(int row, const QList<int> &roles = {});
    void clearAll();

private:
    QList<Entry> m_entries;
};

class WaylibPopupListModel final : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        SurfaceRole = Qt::UserRole + 1,
        PopupSurfaceRole,
        ParentSurfaceRole,
        PopupXRole,
        PopupYRole
    };

    struct Entry {
        QPointer<WAYLIB_SERVER_NAMESPACE::WXdgPopupSurface> popupSurface;
    };

    explicit WaylibPopupListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int indexOf(WAYLIB_SERVER_NAMESPACE::WXdgPopupSurface *popup) const;
    const QList<Entry> &entries() const noexcept { return m_entries; }

    void appendEntry(const Entry &entry);
    void removeRowAt(int row);
    void notifyRowChanged(int row, const QList<int> &roles = {});
    void clearAll();

private:
    QList<Entry> m_entries;
};

class WaylibXWaylandOverlayModel final : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        SurfaceRole = Qt::UserRole + 1,
        XWaylandSurfaceRole,
        OverlayXRole,
        OverlayYRole,
        OverlayWidthRole,
        OverlayHeightRole
    };

    struct Entry {
        QPointer<WAYLIB_SERVER_NAMESPACE::WXWaylandSurface> xwaylandSurface;
    };

    explicit WaylibXWaylandOverlayModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int indexOf(WAYLIB_SERVER_NAMESPACE::WXWaylandSurface *surface) const;
    const QList<Entry> &entries() const noexcept { return m_entries; }

    void appendEntry(const Entry &entry);
    void removeRowAt(int row);
    void notifyRowChanged(int row, const QList<int> &roles = {});
    void clearAll();

private:
    QList<Entry> m_entries;
};

class WaylibSurfaceAdapter final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QList<QObject *> surfaces READ surfaces NOTIFY surfacesChanged)
    Q_PROPERTY(QAbstractListModel *windowModel READ windowModel CONSTANT)
    Q_PROPERTY(QAbstractListModel *popupModel READ popupModel CONSTANT)
    Q_PROPERTY(QAbstractListModel *xwaylandOverlayModel READ xwaylandOverlayModel CONSTANT)
    Q_PROPERTY(int surfaceCount READ surfaceCount NOTIFY surfacesChanged)
    Q_PROPERTY(int popupCount READ popupCount NOTIFY popupsChanged)
    Q_PROPERTY(int xwaylandOverlayCount READ xwaylandOverlayCount NOTIFY xwaylandOverlaysChanged)
    Q_PROPERTY(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *activeSurface READ activeSurface NOTIFY activeSurfaceChanged)
    Q_PROPERTY(QString activeTitle READ activeTitle NOTIFY activeSurfaceChanged)
    Q_PROPERTY(QString activeAppId READ activeAppId NOTIFY activeSurfaceChanged)
    Q_PROPERTY(QStringList activeAppIds READ activeAppIds NOTIFY surfacesChanged)
    Q_PROPERTY(QVariantList orderedClientSurfaces READ orderedClientSurfaces NOTIFY surfacesChanged)
    Q_PROPERTY(bool hasMaximizedWindowInActiveWorkspace READ hasMaximizedWindowInActiveWorkspace NOTIFY maximizedStateChanged)
    Q_PROPERTY(bool filesWindowOpen READ filesWindowOpen NOTIFY internalWindowsChanged)
    Q_PROPERTY(bool filesWindowMaximized READ filesWindowMaximized NOTIFY internalWindowsChanged)
    Q_PROPERTY(int filesWindowWorkspace READ filesWindowWorkspace NOTIFY internalWindowsChanged)
    Q_PROPERTY(QRectF filesWindowGeometry READ filesWindowGeometry NOTIFY internalWindowsChanged)
    Q_PROPERTY(QRectF filesWindowRestoreGeometry READ filesWindowRestoreGeometry NOTIFY internalWindowsChanged)
    Q_PROPERTY(int filesWindowZOrder READ filesWindowZOrder NOTIFY internalWindowsChanged)
    Q_PROPERTY(bool materialWindowOpen READ materialWindowOpen NOTIFY internalWindowsChanged)
    Q_PROPERTY(bool materialWindowMaximized READ materialWindowMaximized NOTIFY internalWindowsChanged)
    Q_PROPERTY(int materialWindowWorkspace READ materialWindowWorkspace NOTIFY internalWindowsChanged)
    Q_PROPERTY(QRectF materialWindowGeometry READ materialWindowGeometry NOTIFY internalWindowsChanged)
    Q_PROPERTY(QRectF materialWindowRestoreGeometry READ materialWindowRestoreGeometry NOTIFY internalWindowsChanged)
    Q_PROPERTY(int materialWindowZOrder READ materialWindowZOrder NOTIFY internalWindowsChanged)

public:
    explicit WaylibSurfaceAdapter(QObject *parent = nullptr);
    ~WaylibSurfaceAdapter() override = default;

    void attachXdgShell(WAYLIB_SERVER_NAMESPACE::WXdgShell *xdgShell);
    void attachXWayland(WAYLIB_SERVER_NAMESPACE::WXWayland *xwayland);
    void attachServer(WAYLIB_SERVER_NAMESPACE::WServer *server);
    void attachSeat(WAYLIB_SERVER_NAMESPACE::WSeat *seat);
    void attachOutputAdapter(WaylibOutputAdapter *outputAdapter);
    void reset();

    [[nodiscard]] QList<QObject *> surfaces() const;
    [[nodiscard]] QAbstractListModel *windowModel() const noexcept { return m_model; }
    [[nodiscard]] QAbstractListModel *popupModel() const noexcept { return m_popupModel; }
    [[nodiscard]] QAbstractListModel *xwaylandOverlayModel() const noexcept { return m_xwaylandOverlayModel; }
    [[nodiscard]] int surfaceCount() const noexcept { return m_model->rowCount(); }
    [[nodiscard]] int popupCount() const noexcept { return m_popupModel->rowCount(); }
    [[nodiscard]] int xwaylandOverlayCount() const noexcept { return m_xwaylandOverlayModel->rowCount(); }
    [[nodiscard]] WAYLIB_SERVER_NAMESPACE::WToplevelSurface *activeSurface() const noexcept {
        return m_activeSurface.data();
    }
    [[nodiscard]] QString activeTitle() const;
    [[nodiscard]] QString activeAppId() const;
    [[nodiscard]] QStringList activeAppIds() const;

    Q_INVOKABLE void activateSurface(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface);
    Q_INVOKABLE void raiseSurface(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface);
    Q_INVOKABLE void requestClose(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface);
    Q_INVOKABLE void toggleMaximize(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface);
    Q_INVOKABLE void setSurfaceMaximized(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface,
                                         bool maximized,
                                         int clientWidth = 0,
                                         int clientHeight = 0);
    Q_INVOKABLE void toggleMinimize(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface);
    Q_INVOKABLE void focusOrRestore(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface);
    Q_INVOKABLE void resizeSurface(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface,
                                   int width, int height);
    Q_INVOKABLE void closeActiveSurface();
    Q_INVOKABLE void cycleFocus();
    Q_INVOKABLE int zOrderForSurface(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface) const;
    Q_INVOKABLE int surfaceWorkspace(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface) const;
    Q_INVOKABLE void setSurfaceWorkspace(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface, int workspaceIndex);
    Q_INVOKABLE WAYLIB_SERVER_NAMESPACE::WToplevelSurface *topVisibleSurfaceForWorkspace(
        int workspaceIndex,
        WAYLIB_SERVER_NAMESPACE::WToplevelSurface *exclude = nullptr) const;
    Q_INVOKABLE bool hasMaximizedSurfaceInWorkspace(int workspaceIndex) const;
    [[nodiscard]] bool hasMaximizedWindowInActiveWorkspace() const;
    [[nodiscard]] QVariantList orderedClientSurfaces() const;
    Q_INVOKABLE bool isMinimized(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface) const;
    Q_INVOKABLE bool isMaximized(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface) const;
    Q_INVOKABLE bool isSurfaceOpaque(WAYLIB_SERVER_NAMESPACE::WSurface *surface) const;

    // Estado unificado C++ para janelas internas (files / material)
    [[nodiscard]] bool filesWindowOpen() const noexcept { return m_filesWindow.open; }
    [[nodiscard]] bool filesWindowMaximized() const noexcept { return m_filesWindow.maximized; }
    [[nodiscard]] int filesWindowWorkspace() const noexcept { return m_filesWindow.workspaceIndex; }
    [[nodiscard]] QRectF filesWindowGeometry() const noexcept { return m_filesWindow.geometry; }
    [[nodiscard]] QRectF filesWindowRestoreGeometry() const noexcept { return m_filesWindow.restoreGeometry; }
    [[nodiscard]] int filesWindowZOrder() const noexcept { return m_filesWindow.zOrder; }

    [[nodiscard]] bool materialWindowOpen() const noexcept { return m_materialWindow.open; }
    [[nodiscard]] bool materialWindowMaximized() const noexcept { return m_materialWindow.maximized; }
    [[nodiscard]] int materialWindowWorkspace() const noexcept { return m_materialWindow.workspaceIndex; }
    [[nodiscard]] QRectF materialWindowGeometry() const noexcept { return m_materialWindow.geometry; }
    [[nodiscard]] QRectF materialWindowRestoreGeometry() const noexcept { return m_materialWindow.restoreGeometry; }
    [[nodiscard]] int materialWindowZOrder() const noexcept { return m_materialWindow.zOrder; }

    Q_INVOKABLE void initializeInternalWindows(qreal desktopWidth, qreal clientLayerWidth, qreal clientLayerHeight);
    Q_INVOKABLE void raiseInternalWindow(const QString &key);
    Q_INVOKABLE void minimizeInternalWindow(const QString &key);
    Q_INVOKABLE void closeInternalWindow(const QString &key);
    Q_INVOKABLE void toggleInternalWindowMaximized(const QString &key, qreal desktopWidth, qreal desktopHeight);
    Q_INVOKABLE void setInternalWindowGeometry(const QString &key, const QRectF &rect);
    Q_INVOKABLE void setInternalWindowWorkspace(const QString &key, int workspaceIndex);
    Q_INVOKABLE void updateDesktopSizeForInternalWindows(qreal desktopWidth, qreal desktopHeight);

Q_SIGNALS:
    void surfaceAdded(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface);
    void surfaceRemoved(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface);
    void surfacesChanged();
    void popupAdded(WAYLIB_SERVER_NAMESPACE::WXdgPopupSurface *popup);
    void popupRemoved(WAYLIB_SERVER_NAMESPACE::WXdgPopupSurface *popup);
    void popupsChanged();
    void xwaylandOverlaysChanged();
    void activeSurfaceChanged();
    void titleChanged(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface, const QString &title);
    void appIdChanged(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface, const QString &appId);
    void moveRequested(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface);
    void resizeRequested(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface, int edgeFlags);
    void maximizedStateChanged();
    void internalWindowsChanged();
    void internalWindowRaised(const QString &key);

private:
    void onToplevelAdded(WAYLIB_SERVER_NAMESPACE::WXdgToplevelSurface *surface);
    void onToplevelRemoved(WAYLIB_SERVER_NAMESPACE::WXdgToplevelSurface *surface);
    void onXWaylandSurfaceAdded(WAYLIB_SERVER_NAMESPACE::WXWaylandSurface *surface);
    void onXWaylandSurfaceRemoved(WAYLIB_SERVER_NAMESPACE::WXWaylandSurface *surface);
    void registerManagedToplevel(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface, bool isXWayland);
    void registerXWaylandOverlay(WAYLIB_SERVER_NAMESPACE::WXWaylandSurface *surface);
    void removeXWaylandOverlayInternal(WAYLIB_SERVER_NAMESPACE::WXWaylandSurface *surface);
    void onPopupAdded(WAYLIB_SERVER_NAMESPACE::WXdgPopupSurface *popup);
    void onPopupRemoved(WAYLIB_SERVER_NAMESPACE::WXdgPopupSurface *popup);
    void removeSurfaceInternal(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface, bool emitRemoved);
    void removePopupInternal(WAYLIB_SERVER_NAMESPACE::WXdgPopupSurface *popup, bool emitRemoved);
    [[nodiscard]] WAYLIB_SERVER_NAMESPACE::WToplevelSurface *topVisibleSurface(
        WAYLIB_SERVER_NAMESPACE::WToplevelSurface *exclude = nullptr) const;
    void syncSeatFocus(WAYLIB_SERVER_NAMESPACE::WToplevelSurface *surface);
    void scheduleDisplayFlush();

    struct InternalWindowState {
        bool open = false;
        bool maximized = false;
        int workspaceIndex = 0;
        int zOrder = 31;
        QRectF geometry;
        QRectF restoreGeometry;
    };

    InternalWindowState *internalStateForKey(const QString &key);
    const InternalWindowState *internalStateForKey(const QString &key) const;

    WaylibSurfaceListModel *m_model = nullptr;
    WaylibPopupListModel *m_popupModel = nullptr;
    WaylibXWaylandOverlayModel *m_xwaylandOverlayModel = nullptr;
    QPointer<WAYLIB_SERVER_NAMESPACE::WServer> m_server;
    QPointer<WAYLIB_SERVER_NAMESPACE::WXdgShell> m_xdgShell;
    QPointer<WAYLIB_SERVER_NAMESPACE::WXWayland> m_xwayland;
    QPointer<WAYLIB_SERVER_NAMESPACE::WSeat> m_seat;
    QPointer<WaylibOutputAdapter> m_outputAdapter;
    QPointer<WAYLIB_SERVER_NAMESPACE::WToplevelSurface> m_activeSurface;
    InternalWindowState m_filesWindow{false, false, 0, 31, QRectF(48, 68, 701, 534), QRectF(48, 72, 701, 534)};
    InternalWindowState m_materialWindow{false, false, 0, 32, QRectF(520, 68, 700, 534), QRectF(520, 72, 700, 534)};
    quint64 m_nextSurfaceId = 0;
    quint64 m_flushGeneration = 0;
    int m_nextZOrder = 0;
};

} // namespace Systalia::Compositor::WaylibBackend
