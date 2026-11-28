#include "WaylibSurfaceAdapter.hpp"
#include "WaylibOutputAdapter.hpp"
#include "WaylibWindowController.hpp"
#include "WorkspaceManagerService.hpp"

#include <woutput.h>
#include <wseat.h>
#include <wserver.h>
#include <wsurface.h>
#include <wxdgshell.h>
#include <wxdgtoplevelsurface.h>
#include <wxwayland.h>
#include <wxwaylandsurface.h>

#include <wlr_all.h>

#include <QDebug>
#include <QTimer>

WAYLIB_SERVER_USE_NAMESPACE

namespace Systalia::Compositor::WaylibBackend {

WaylibSurfaceListModel::WaylibSurfaceListModel(QObject *parent)
    : QAbstractListModel(parent) {}

int WaylibSurfaceListModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_entries.size());
}

QVariant WaylibSurfaceListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }
    const Entry &entry = m_entries.at(index.row());
    WToplevelSurface *toplevel = entry.shellSurface.data();

    switch (role) {
    case SurfaceRole:
        return QVariant::fromValue(toplevel ? toplevel->surface() : nullptr);
    case ShellSurfaceRole:
        return QVariant::fromValue(toplevel);
    case TitleRole:
        return toplevel ? toplevel->title() : QString();
    case AppIdRole:
        return toplevel ? toplevel->appId() : QString();
    case ActivatedRole:
        return entry.activated || (toplevel && toplevel->isActivated());
    case MinimizedRole:
        return entry.minimized;
    case MaximizedRole:
        return entry.maximized;
    case SurfaceIdRole:
        return static_cast<quint64>(entry.surfaceId);
    case ZOrderRole:
        return entry.zOrder;
    case WorkspaceIndexRole:
        return entry.workspaceIndex;
    case IsXWaylandRole:
        return entry.isXWayland;
    default:
        return {};
    }
}

QHash<int, QByteArray> WaylibSurfaceListModel::roleNames() const {
    return {
        {SurfaceRole, "surface"},
        {ShellSurfaceRole, "shellSurface"},
        {TitleRole, "title"},
        {AppIdRole, "appId"},
        {ActivatedRole, "activated"},
        {MinimizedRole, "minimized"},
        {MaximizedRole, "maximized"},
        {SurfaceIdRole, "surfaceId"},
        {ZOrderRole, "zOrder"},
        {WorkspaceIndexRole, "workspaceIndex"},
        {IsXWaylandRole, "isXWayland"},
    };
}

int WaylibSurfaceListModel::indexOf(WToplevelSurface *surface) const {
    if (!surface) {
        return -1;
    }
    for (int i = 0; i < static_cast<int>(m_entries.size()); ++i) {
        if (m_entries.at(i).shellSurface.data() == surface) {
            return i;
        }
    }
    return -1;
}

WaylibSurfaceListModel::Entry *WaylibSurfaceListModel::entryAt(int row) {
    if (row < 0 || row >= rowCount()) {
        return nullptr;
    }
    return &m_entries[row];
}

const WaylibSurfaceListModel::Entry *WaylibSurfaceListModel::entryAt(int row) const {
    if (row < 0 || row >= rowCount()) {
        return nullptr;
    }
    return &m_entries.at(row);
}

void WaylibSurfaceListModel::appendEntry(const Entry &entry) {
    const int row = rowCount();
    beginInsertRows(QModelIndex(), row, row);
    m_entries.append(entry);
    endInsertRows();
}

void WaylibSurfaceListModel::removeRowAt(int row) {
    if (row < 0 || row >= rowCount()) {
        return;
    }
    beginRemoveRows(QModelIndex(), row, row);
    m_entries.removeAt(row);
    endRemoveRows();
}

void WaylibSurfaceListModel::notifyRowChanged(int row, const QList<int> &roles) {
    if (row < 0 || row >= rowCount()) {
        return;
    }
    const QModelIndex idx = index(row, 0);
    Q_EMIT dataChanged(idx, idx, roles);
}

void WaylibSurfaceListModel::clearAll() {
    if (m_entries.isEmpty()) {
        return;
    }
    beginResetModel();
    m_entries.clear();
    endResetModel();
}

WaylibPopupListModel::WaylibPopupListModel(QObject *parent)
    : QAbstractListModel(parent) {}

int WaylibPopupListModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_entries.size());
}

QVariant WaylibPopupListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }
    WXdgPopupSurface *popup = m_entries.at(index.row()).popupSurface.data();
    switch (role) {
    case SurfaceRole:
        return QVariant::fromValue(popup ? popup->surface() : nullptr);
    case PopupSurfaceRole:
        return QVariant::fromValue(popup);
    case ParentSurfaceRole:
        return QVariant::fromValue(popup ? popup->parentSurface() : nullptr);
    case PopupXRole:
        return popup ? popup->getPopupPosition().x() : 0.0;
    case PopupYRole:
        return popup ? popup->getPopupPosition().y() : 0.0;
    default:
        return {};
    }
}

QHash<int, QByteArray> WaylibPopupListModel::roleNames() const {
    return {
        {SurfaceRole, "surface"},
        {PopupSurfaceRole, "popupSurface"},
        {ParentSurfaceRole, "parentSurface"},
        {PopupXRole, "popupX"},
        {PopupYRole, "popupY"},
    };
}

int WaylibPopupListModel::indexOf(WXdgPopupSurface *popup) const {
    if (!popup) {
        return -1;
    }
    for (int i = 0; i < static_cast<int>(m_entries.size()); ++i) {
        if (m_entries.at(i).popupSurface.data() == popup) {
            return i;
        }
    }
    return -1;
}

void WaylibPopupListModel::appendEntry(const Entry &entry) {
    const int row = rowCount();
    beginInsertRows(QModelIndex(), row, row);
    m_entries.append(entry);
    endInsertRows();
}

void WaylibPopupListModel::removeRowAt(int row) {
    if (row < 0 || row >= rowCount()) {
        return;
    }
    beginRemoveRows(QModelIndex(), row, row);
    m_entries.removeAt(row);
    endRemoveRows();
}

void WaylibPopupListModel::notifyRowChanged(int row, const QList<int> &roles) {
    if (row < 0 || row >= rowCount()) {
        return;
    }
    const QModelIndex idx = index(row, 0);
    Q_EMIT dataChanged(idx, idx, roles);
}

void WaylibPopupListModel::clearAll() {
    if (m_entries.isEmpty()) {
        return;
    }
    beginResetModel();
    m_entries.clear();
    endResetModel();
}

WaylibSurfaceAdapter::WaylibSurfaceAdapter(QObject *parent)
    : QObject(parent),
      m_model(new WaylibSurfaceListModel(this)),
      m_popupModel(new WaylibPopupListModel(this)),
      m_xwaylandOverlayModel(new WaylibXWaylandOverlayModel(this)) {
    if (auto *wsMgr = WorkspaceManagerService::instance()) {
        connect(wsMgr, &WorkspaceManagerService::currentWorkspaceChanged,
                this, &WaylibSurfaceAdapter::maximizedStateChanged);
    }
}

WaylibXWaylandOverlayModel::WaylibXWaylandOverlayModel(QObject *parent)
    : QAbstractListModel(parent) {}

int WaylibXWaylandOverlayModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_entries.size());
}

QVariant WaylibXWaylandOverlayModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }
    WXWaylandSurface *xw = m_entries.at(index.row()).xwaylandSurface.data();
    const QRect geom = xw ? xw->geometry() : QRect();
    switch (role) {
    case SurfaceRole:
        return QVariant::fromValue(xw ? xw->surface() : nullptr);
    case XWaylandSurfaceRole:
        return QVariant::fromValue(xw);
    case OverlayXRole:
        return geom.x();
    case OverlayYRole:
        return geom.y();
    case OverlayWidthRole:
        return geom.width();
    case OverlayHeightRole:
        return geom.height();
    default:
        return {};
    }
}

QHash<int, QByteArray> WaylibXWaylandOverlayModel::roleNames() const {
    return {
        {SurfaceRole, "surface"},
        {XWaylandSurfaceRole, "xwaylandSurface"},
        {OverlayXRole, "overlayX"},
        {OverlayYRole, "overlayY"},
        {OverlayWidthRole, "overlayWidth"},
        {OverlayHeightRole, "overlayHeight"},
    };
}

int WaylibXWaylandOverlayModel::indexOf(WXWaylandSurface *surface) const {
    if (!surface) {
        return -1;
    }
    for (int i = 0; i < static_cast<int>(m_entries.size()); ++i) {
        if (m_entries.at(i).xwaylandSurface.data() == surface) {
            return i;
        }
    }
    return -1;
}

void WaylibXWaylandOverlayModel::appendEntry(const Entry &entry) {
    const int row = rowCount();
    beginInsertRows(QModelIndex(), row, row);
    m_entries.append(entry);
    endInsertRows();
}

void WaylibXWaylandOverlayModel::removeRowAt(int row) {
    if (row < 0 || row >= rowCount()) {
        return;
    }
    beginRemoveRows(QModelIndex(), row, row);
    m_entries.removeAt(row);
    endRemoveRows();
}

void WaylibXWaylandOverlayModel::notifyRowChanged(int row, const QList<int> &roles) {
    if (row < 0 || row >= rowCount()) {
        return;
    }
    const QModelIndex idx = index(row, 0);
    Q_EMIT dataChanged(idx, idx, roles);
}

void WaylibXWaylandOverlayModel::clearAll() {
    if (m_entries.isEmpty()) {
        return;
    }
    beginResetModel();
    m_entries.clear();
    endResetModel();
}

void WaylibSurfaceAdapter::attachXdgShell(WXdgShell *xdgShell) {
    if (m_xdgShell == xdgShell) {
        return;
    }
    if (m_xdgShell) {
        m_xdgShell->disconnect(this);
    }
    m_xdgShell = xdgShell;
    if (!m_xdgShell) {
        return;
    }
    connect(m_xdgShell, &WXdgShell::toplevelSurfaceAdded,
            this, &WaylibSurfaceAdapter::onToplevelAdded);
    connect(m_xdgShell, &WXdgShell::toplevelSurfaceRemoved,
            this, &WaylibSurfaceAdapter::onToplevelRemoved);
    connect(m_xdgShell, &WXdgShell::popupSurfaceAdded,
            this, &WaylibSurfaceAdapter::onPopupAdded);
    connect(m_xdgShell, &WXdgShell::popupSurfaceRemoved,
            this, &WaylibSurfaceAdapter::onPopupRemoved);
}

void WaylibSurfaceAdapter::attachXWayland(WXWayland *xwayland) {
    if (m_xwayland == xwayland) {
        return;
    }
    if (m_xwayland) {
        m_xwayland->disconnect(this);
    }
    m_xwayland = xwayland;
    if (!m_xwayland) {
        return;
    }
    connect(m_xwayland, &WXWayland::surfaceAdded,
            this, &WaylibSurfaceAdapter::onXWaylandSurfaceAdded);
    connect(m_xwayland, &WXWayland::surfaceRemoved,
            this, &WaylibSurfaceAdapter::onXWaylandSurfaceRemoved);
}

void WaylibSurfaceAdapter::attachServer(WServer *server) {
    m_server = server;
}

void WaylibSurfaceAdapter::attachSeat(WSeat *seat) {
    m_seat = seat;
}

void WaylibSurfaceAdapter::attachOutputAdapter(WaylibOutputAdapter *outputAdapter) {
    if (m_outputAdapter == outputAdapter) {
        return;
    }
    if (m_outputAdapter) {
        m_outputAdapter->disconnect(this);
    }
    m_outputAdapter = outputAdapter;
    if (m_outputAdapter) {
        connect(m_outputAdapter, &WaylibOutputAdapter::outputReady,
                this, [this](WOutput *output) {
            if (!output) {
                return;
            }
            for (const auto &entry : m_model->entries()) {
                if (entry.shellSurface && entry.shellSurface->surface()) {
                    entry.shellSurface->surface()->enterOutput(output);
                }
            }
            for (const auto &popupEntry : m_popupModel->entries()) {
                if (popupEntry.popupSurface && popupEntry.popupSurface->surface()) {
                    popupEntry.popupSurface->surface()->enterOutput(output);
                }
            }
            for (const auto &xwEntry : m_xwaylandOverlayModel->entries()) {
                if (xwEntry.xwaylandSurface && xwEntry.xwaylandSurface->surface()) {
                    xwEntry.xwaylandSurface->surface()->enterOutput(output);
                }
            }
        });
    }
}

void WaylibSurfaceAdapter::reset() {
    ++m_flushGeneration;
    if (m_xdgShell) {
        m_xdgShell->disconnect(this);
        m_xdgShell.clear();
    }
    if (m_xwayland) {
        m_xwayland->disconnect(this);
        m_xwayland.clear();
    }
    const auto entries = m_model->entries();
    for (const auto &entry : entries) {
        if (entry.shellSurface) {
            entry.shellSurface->disconnect(this);
        }
    }
    const auto popups = m_popupModel->entries();
    for (const auto &popupEntry : popups) {
        if (popupEntry.popupSurface) {
            popupEntry.popupSurface->disconnect(this);
        }
    }
    const auto overlays = m_xwaylandOverlayModel->entries();
    for (const auto &overlayEntry : overlays) {
        if (overlayEntry.xwaylandSurface) {
            overlayEntry.xwaylandSurface->disconnect(this);
        }
    }
    const bool hadPopups = (m_popupModel->rowCount() > 0);
    const bool hadOverlays = (m_xwaylandOverlayModel->rowCount() > 0);
    const bool hadEntries = (m_model->rowCount() > 0);
    const bool hadActive = !m_activeSurface.isNull();
    m_activeSurface.clear();
    if (m_seat && m_seat->handle()) {
        m_seat->clearKeyboardFocusSurface();
    }
    if (hadOverlays) {
        m_xwaylandOverlayModel->clearAll();
        Q_EMIT xwaylandOverlaysChanged();
    }
    if (hadPopups) {
        m_popupModel->clearAll();
        Q_EMIT popupsChanged();
    }
    if (hadEntries) {
        m_model->clearAll();
        Q_EMIT surfacesChanged();
        Q_EMIT maximizedStateChanged();
    }
    if (hadActive) {
        Q_EMIT activeSurfaceChanged();
    }
}

QList<QObject *> WaylibSurfaceAdapter::surfaces() const {
    QList<QObject *> result;
    const auto &entries = m_model->entries();
    result.reserve(entries.size());
    for (const auto &entry : entries) {
        if (entry.shellSurface) {
            result.append(entry.shellSurface.data());
        }
    }
    return result;
}

QString WaylibSurfaceAdapter::activeTitle() const {
    return m_activeSurface ? m_activeSurface->title() : QString();
}

QString WaylibSurfaceAdapter::activeAppId() const {
    return m_activeSurface ? m_activeSurface->appId() : QString();
}

QStringList WaylibSurfaceAdapter::activeAppIds() const {
    QStringList ids;
    if (m_activeSurface) {
        const QString appId = m_activeSurface->appId();
        if (!appId.isEmpty()) {
            ids.append(appId);
        }
    }
    return ids;
}

void WaylibSurfaceAdapter::activateSurface(WToplevelSurface *surface) {
    if (!surface) {
        WToplevelSurface *previous = m_activeSurface.data();
        if (previous) {
            const int prevRow = m_model->indexOf(previous);
            if (auto *prevEntry = m_model->entryAt(prevRow)) {
                prevEntry->activated = false;
                m_model->notifyRowChanged(prevRow, {WaylibSurfaceListModel::ActivatedRole});
            }
            previous->setActivate(false);
        }
        const bool changed = !m_activeSurface.isNull();
        m_activeSurface.clear();
        syncSeatFocus(nullptr);
        if (changed) {
            Q_EMIT activeSurfaceChanged();
            Q_EMIT surfacesChanged();
        }
        return;
    }

    const int targetRow = m_model->indexOf(surface);
    if (targetRow < 0) {
        return;
    }

    auto *targetEntry = m_model->entryAt(targetRow);
    if (!targetEntry) {
        return;
    }

    if (targetEntry->minimized) {
        targetEntry->minimized = false;
        surface->setMinimize(false);
    }

    WToplevelSurface *previous = m_activeSurface.data();
    const bool activeChanged = (previous != surface);
    if (previous && previous != surface) {
        const int prevRow = m_model->indexOf(previous);
        if (auto *prevEntry = m_model->entryAt(prevRow)) {
            prevEntry->activated = false;
            m_model->notifyRowChanged(prevRow, {WaylibSurfaceListModel::ActivatedRole});
        }
        previous->setActivate(false);
    }

    targetEntry->zOrder = ++m_nextZOrder;
    targetEntry->activated = true;
    m_activeSurface = surface;
    surface->setActivate(true);
    syncSeatFocus(surface);

    m_model->notifyRowChanged(targetRow, {
        WaylibSurfaceListModel::ActivatedRole,
        WaylibSurfaceListModel::MinimizedRole,
        WaylibSurfaceListModel::ZOrderRole
    });

    if (activeChanged) {
        Q_EMIT activeSurfaceChanged();
        Q_EMIT surfacesChanged();
    }
}

void WaylibSurfaceAdapter::raiseSurface(WToplevelSurface *surface) {
    const int row = m_model->indexOf(surface);
    if (row < 0) {
        return;
    }
    if (auto *entry = m_model->entryAt(row)) {
        entry->zOrder = ++m_nextZOrder;
        m_model->notifyRowChanged(row, {WaylibSurfaceListModel::ZOrderRole});
    }
}

void WaylibSurfaceAdapter::requestClose(WToplevelSurface *surface) {
    if (!surface || m_model->indexOf(surface) < 0) {
        return;
    }
    surface->close();
}

void WaylibSurfaceAdapter::toggleMaximize(WToplevelSurface *surface) {
    const int row = m_model->indexOf(surface);
    if (row < 0) {
        return;
    }
    auto *entry = m_model->entryAt(row);
    if (!entry) {
        return;
    }
    setSurfaceMaximized(surface, !entry->maximized);
}

void WaylibSurfaceAdapter::setSurfaceMaximized(WToplevelSurface *surface,
                                               bool maximized,
                                               int clientWidth,
                                               int clientHeight) {
    const int row = m_model->indexOf(surface);
    if (row < 0) {
        return;
    }
    auto *entry = m_model->entryAt(row);
    if (!entry) {
        return;
    }
    entry->maximized = maximized;
    surface->setMaximize(entry->maximized);
    if (clientWidth > 0 && clientHeight > 0) {
        surface->resize(QSize(clientWidth, clientHeight));
    }
    scheduleDisplayFlush();
    m_model->notifyRowChanged(row, {WaylibSurfaceListModel::MaximizedRole});
    Q_EMIT maximizedStateChanged();
    activateSurface(surface);
}

void WaylibSurfaceAdapter::toggleMinimize(WToplevelSurface *surface) {
    const int row = m_model->indexOf(surface);
    if (row < 0) {
        return;
    }
    auto *entry = m_model->entryAt(row);
    if (!entry) {
        return;
    }
    entry->minimized = !entry->minimized;
    surface->setMinimize(entry->minimized);
    Q_EMIT maximizedStateChanged();

    if (entry->minimized && m_activeSurface.data() == surface) {
        entry->activated = false;
        surface->setActivate(false);
        m_model->notifyRowChanged(row, {
            WaylibSurfaceListModel::MinimizedRole,
            WaylibSurfaceListModel::ActivatedRole
        });
        WToplevelSurface *next = topVisibleSurface(surface);
        activateSurface(next);
    } else if (!entry->minimized) {
        m_model->notifyRowChanged(row, {WaylibSurfaceListModel::MinimizedRole});
        activateSurface(surface);
    } else {
        m_model->notifyRowChanged(row, {WaylibSurfaceListModel::MinimizedRole});
    }
}

void WaylibSurfaceAdapter::focusOrRestore(WToplevelSurface *surface) {
    if (!surface || m_model->indexOf(surface) < 0) {
        return;
    }
    activateSurface(surface);
}

void WaylibSurfaceAdapter::resizeSurface(WToplevelSurface *surface, int width, int height) {
    if (!surface || m_model->indexOf(surface) < 0 || width <= 0 || height <= 0) {
        return;
    }
    surface->resize(QSize(width, height));
    scheduleDisplayFlush();
}

void WaylibSurfaceAdapter::scheduleDisplayFlush() {
    if (!m_server || !m_server->isRunning() || !m_server->handle()) {
        return;
    }
    const quint64 generation = m_flushGeneration;
    const QPointer<WServer> safeServer(m_server);
    QTimer::singleShot(0, this, [this, safeServer, generation]() {
        if (generation != m_flushGeneration || !safeServer || !safeServer->isRunning()) {
            return;
        }
        if (wl_display *display = safeServer->handle()) {
            wl_event_loop_dispatch(wl_display_get_event_loop(display), 0);
            wl_display_flush_clients(display);
        }
    });
}

void WaylibSurfaceAdapter::closeActiveSurface() {
    if (m_activeSurface) {
        requestClose(m_activeSurface.data());
    }
}

void WaylibSurfaceAdapter::cycleFocus() {
    const auto &entries = m_model->entries();
    if (entries.isEmpty()) {
        return;
    }
    const int activeWs = WorkspaceManagerService::instance()
                             ? WorkspaceManagerService::instance()->currentWorkspace()
                             : 0;
    if (!m_activeSurface) {
        activateSurface(topVisibleSurface());
        return;
    }
    const int currentRow = m_model->indexOf(m_activeSurface.data());
    const int count = static_cast<int>(entries.size());
    for (int offset = 1; offset <= count; ++offset) {
        const int nextRow = (currentRow + offset) % count;
        const auto &candidate = entries.at(nextRow);
        if (candidate.shellSurface && !candidate.minimized && candidate.workspaceIndex == activeWs) {
            activateSurface(candidate.shellSurface.data());
            return;
        }
    }
    for (int offset = 1; offset <= count; ++offset) {
        const int nextRow = (currentRow + offset) % count;
        const auto &candidate = entries.at(nextRow);
        if (candidate.shellSurface && !candidate.minimized) {
            activateSurface(candidate.shellSurface.data());
            return;
        }
    }
}

int WaylibSurfaceListModelRowOrMinusOne(const WaylibSurfaceListModel *model,
                                        WXdgToplevelSurface *surface) {
    return model ? model->indexOf(surface) : -1;
}

int WaylibSurfaceAdapter::zOrderForSurface(WToplevelSurface *surface) const {
    const int row = m_model->indexOf(surface);
    if (const auto *entry = m_model->entryAt(row)) {
        return entry->zOrder;
    }
    return -1;
}

int WaylibSurfaceAdapter::surfaceWorkspace(WToplevelSurface *surface) const {
    const int row = m_model->indexOf(surface);
    if (const auto *entry = m_model->entryAt(row)) {
        return entry->workspaceIndex;
    }
    return 0;
}

void WaylibSurfaceAdapter::setSurfaceWorkspace(WToplevelSurface *surface, int workspaceIndex) {
    const int row = m_model->indexOf(surface);
    if (row < 0) {
        return;
    }
    const int totalWs = WorkspaceManagerService::instance()
                            ? WorkspaceManagerService::instance()->totalWorkspaces()
                            : WorkspaceManagerService::kDefaultTotalWorkspaces;
    const int clamped = qBound(0, workspaceIndex, qMax(0, totalWs - 1));
    if (auto *entry = m_model->entryAt(row)) {
        if (entry->workspaceIndex == clamped) {
            return;
        }
        entry->workspaceIndex = clamped;
        m_model->notifyRowChanged(row, {WaylibSurfaceListModel::WorkspaceIndexRole});
        Q_EMIT maximizedStateChanged();
    }
}

bool WaylibSurfaceAdapter::hasMaximizedSurfaceInWorkspace(int workspaceIndex) const {
    const auto &entries = m_model->entries();
    for (const auto &entry : entries) {
        if (entry.shellSurface && entry.maximized && !entry.minimized && entry.workspaceIndex == workspaceIndex) {
            return true;
        }
    }
    return false;
}

bool WaylibSurfaceAdapter::hasMaximizedWindowInActiveWorkspace() const {
    const int ws = WorkspaceManagerService::instance()
                       ? WorkspaceManagerService::instance()->currentWorkspace()
                       : 0;
    if (m_filesWindow.open && m_filesWindow.maximized && m_filesWindow.workspaceIndex == ws) {
        return true;
    }
    if (m_materialWindow.open && m_materialWindow.maximized && m_materialWindow.workspaceIndex == ws) {
        return true;
    }
    return hasMaximizedSurfaceInWorkspace(ws);
}

QVariantList WaylibSurfaceAdapter::orderedClientSurfaces() const {
    QList<const WaylibSurfaceListModel::Entry *> sorted;
    const auto &entries = m_model->entries();
    sorted.reserve(entries.size());
    for (const auto &entry : entries) {
        if (entry.shellSurface && !entry.minimized) {
            sorted.append(&entry);
        }
    }
    std::sort(sorted.begin(), sorted.end(), [](const auto *a, const auto *b) {
        return a->zOrder < b->zOrder;
    });
    QVariantList result;
    result.reserve(sorted.size());
    for (const auto *entry : sorted) {
        result.append(QVariant::fromValue(static_cast<QObject *>(entry->shellSurface.data())));
    }
    return result;
}

WaylibSurfaceAdapter::InternalWindowState *WaylibSurfaceAdapter::internalStateForKey(const QString &key) {
    if (key == QLatin1String("files")) {
        return &m_filesWindow;
    }
    if (key == QLatin1String("material")) {
        return &m_materialWindow;
    }
    return nullptr;
}

const WaylibSurfaceAdapter::InternalWindowState *WaylibSurfaceAdapter::internalStateForKey(const QString &key) const {
    if (key == QLatin1String("files")) {
        return &m_filesWindow;
    }
    if (key == QLatin1String("material")) {
        return &m_materialWindow;
    }
    return nullptr;
}

void WaylibSurfaceAdapter::initializeInternalWindows(qreal desktopWidth, qreal clientLayerWidth, qreal clientLayerHeight) {
    const qreal filesW = std::min<qreal>(701.0, std::max<qreal>(520.0, clientLayerWidth - 16.0));
    const qreal filesH = std::min<qreal>(534.0, std::max<qreal>(400.0, clientLayerHeight - 16.0));
    const qreal filesX = std::max<qreal>(8.0, std::min<qreal>(48.0, desktopWidth - filesW - 16.0));
    m_filesWindow.geometry = QRectF(filesX, 68.0, filesW, filesH);
    m_filesWindow.restoreGeometry = m_filesWindow.geometry;

    const qreal matW = std::min<qreal>(700.0, std::max<qreal>(520.0, clientLayerWidth - 16.0));
    const qreal matH = std::min<qreal>(534.0, std::max<qreal>(400.0, clientLayerHeight - 16.0));
    const qreal matX = std::max<qreal>(8.0, desktopWidth - matW - 32.0);
    m_materialWindow.geometry = QRectF(matX, 68.0, matW, matH);
    m_materialWindow.restoreGeometry = m_materialWindow.geometry;

    Q_EMIT internalWindowsChanged();
}

void WaylibSurfaceAdapter::raiseInternalWindow(const QString &key) {
    InternalWindowState *state = internalStateForKey(key);
    if (!state) {
        return;
    }
    if (auto *wsMgr = WorkspaceManagerService::instance()) {
        wsMgr->switchToWorkspace(state->workspaceIndex);
    }
    state->open = true;
    if (key == QLatin1String("files")) {
        m_filesWindow.zOrder = 32;
        m_materialWindow.zOrder = 31;
    } else {
        m_materialWindow.zOrder = 32;
        m_filesWindow.zOrder = 31;
    }
    Q_EMIT internalWindowsChanged();
    Q_EMIT maximizedStateChanged();
    Q_EMIT internalWindowRaised(key);
}

void WaylibSurfaceAdapter::minimizeInternalWindow(const QString &key) {
    InternalWindowState *state = internalStateForKey(key);
    if (!state) {
        return;
    }
    state->open = false;
    Q_EMIT internalWindowsChanged();
    Q_EMIT maximizedStateChanged();
}

void WaylibSurfaceAdapter::closeInternalWindow(const QString &key) {
    InternalWindowState *state = internalStateForKey(key);
    if (!state) {
        return;
    }
    if (state->maximized) {
        state->geometry = state->restoreGeometry;
        state->maximized = false;
    }
    state->open = false;
    Q_EMIT internalWindowsChanged();
    Q_EMIT maximizedStateChanged();
}

void WaylibSurfaceAdapter::toggleInternalWindowMaximized(const QString &key, qreal desktopWidth, qreal desktopHeight) {
    InternalWindowState *state = internalStateForKey(key);
    if (!state) {
        return;
    }
    if (state->maximized) {
        state->geometry = state->restoreGeometry;
        state->maximized = false;
        Q_EMIT internalWindowsChanged();
        Q_EMIT maximizedStateChanged();
        return;
    }
    state->restoreGeometry = state->geometry;
    const QRectF bounds = WaylibWindowController::computeMaximizedBounds(desktopWidth, desktopHeight);
    state->geometry = QRectF(bounds.x(),
                             bounds.y(),
                             std::max<qreal>(520.0, bounds.width()),
                             std::max<qreal>(400.0, bounds.height()));
    state->maximized = true;
    raiseInternalWindow(key);
}

void WaylibSurfaceAdapter::setInternalWindowGeometry(const QString &key, const QRectF &rect) {
    InternalWindowState *state = internalStateForKey(key);
    if (!state || state->geometry == rect) {
        return;
    }
    state->geometry = rect;
    if (!state->maximized) {
        state->restoreGeometry = rect;
    }
    Q_EMIT internalWindowsChanged();
}

void WaylibSurfaceAdapter::setInternalWindowWorkspace(const QString &key, int workspaceIndex) {
    InternalWindowState *state = internalStateForKey(key);
    if (!state) {
        return;
    }
    const int totalWs = WorkspaceManagerService::instance()
                            ? WorkspaceManagerService::instance()->totalWorkspaces()
                            : WorkspaceManagerService::kDefaultTotalWorkspaces;
    const int clamped = qBound(0, workspaceIndex, qMax(0, totalWs - 1));
    if (state->workspaceIndex != clamped) {
        state->workspaceIndex = clamped;
        Q_EMIT internalWindowsChanged();
        Q_EMIT maximizedStateChanged();
    }
}

void WaylibSurfaceAdapter::updateDesktopSizeForInternalWindows(qreal desktopWidth, qreal desktopHeight) {
    const QRectF bounds = WaylibWindowController::computeMaximizedBounds(desktopWidth, desktopHeight);
    const QRectF maxRect(bounds.x(),
                         bounds.y(),
                         std::max<qreal>(520.0, bounds.width()),
                         std::max<qreal>(400.0, bounds.height()));
    bool changed = false;
    if (m_filesWindow.maximized && m_filesWindow.geometry != maxRect) {
        m_filesWindow.geometry = maxRect;
        changed = true;
    }
    if (m_materialWindow.maximized && m_materialWindow.geometry != maxRect) {
        m_materialWindow.geometry = maxRect;
        changed = true;
    }
    if (changed) {
        Q_EMIT internalWindowsChanged();
    }
}

bool WaylibSurfaceAdapter::isMinimized(WToplevelSurface *surface) const {
    const int row = m_model->indexOf(surface);
    if (const auto *entry = m_model->entryAt(row)) {
        return entry->minimized;
    }
    return false;
}

bool WaylibSurfaceAdapter::isMaximized(WToplevelSurface *surface) const {
    const int row = m_model->indexOf(surface);
    if (const auto *entry = m_model->entryAt(row)) {
        return entry->maximized;
    }
    return false;
}

bool WaylibSurfaceAdapter::isSurfaceOpaque(WSurface *surface) const {
    if (!surface || !surface->handle()) {
        return false;
    }
    return pixman_region32_not_empty(&surface->handle()->opaque_region) != 0;
}

void WaylibSurfaceAdapter::onToplevelAdded(WXdgToplevelSurface *surface) {
    registerManagedToplevel(surface, false);
}

void WaylibSurfaceAdapter::onToplevelRemoved(WXdgToplevelSurface *surface) {
    removeSurfaceInternal(surface, true);
}

void WaylibSurfaceAdapter::onXWaylandSurfaceAdded(WXWaylandSurface *surface) {
    if (!surface) {
        return;
    }
    if (surface->isBypassManager()) {
        registerXWaylandOverlay(surface);
    } else {
        registerManagedToplevel(surface, true);
    }
}

void WaylibSurfaceAdapter::onXWaylandSurfaceRemoved(WXWaylandSurface *surface) {
    if (!surface) {
        return;
    }
    removeXWaylandOverlayInternal(surface);
    removeSurfaceInternal(surface, true);
}

void WaylibSurfaceAdapter::registerXWaylandOverlay(WXWaylandSurface *surface) {
    if (!surface || m_xwaylandOverlayModel->indexOf(surface) >= 0) {
        return;
    }
    WaylibXWaylandOverlayModel::Entry entry;
    entry.xwaylandSurface = surface;
    m_xwaylandOverlayModel->appendEntry(entry);

    if (surface->surface() && m_outputAdapter && m_outputAdapter->primaryOutput()) {
        surface->surface()->enterOutput(m_outputAdapter->primaryOutput());
    }

    QPointer<WXWaylandSurface> safeXw(surface);
    connect(surface, &WToplevelSurface::surfaceChanged, this, [this, safeXw]() {
        if (!safeXw) {
            return;
        }
        const int row = m_xwaylandOverlayModel->indexOf(safeXw.data());
        if (row >= 0) {
            m_xwaylandOverlayModel->notifyRowChanged(row, {WaylibXWaylandOverlayModel::SurfaceRole});
        }
        if (safeXw->surface() && m_outputAdapter && m_outputAdapter->primaryOutput()) {
            safeXw->surface()->enterOutput(m_outputAdapter->primaryOutput());
        }
    });
    connect(surface, &WXWaylandSurface::geometryChanged, this, [this, safeXw]() {
        if (!safeXw) {
            return;
        }
        const int row = m_xwaylandOverlayModel->indexOf(safeXw.data());
        if (row >= 0) {
            m_xwaylandOverlayModel->notifyRowChanged(row, {
                WaylibXWaylandOverlayModel::OverlayXRole,
                WaylibXWaylandOverlayModel::OverlayYRole,
                WaylibXWaylandOverlayModel::OverlayWidthRole,
                WaylibXWaylandOverlayModel::OverlayHeightRole,
            });
        }
    });
    connect(surface, &WXWaylandSurface::requestConfigure,
            this, [this, safeXw](QRect geometry, WXWaylandSurface::ConfigureFlags) {
        if (!safeXw) {
            return;
        }
        safeXw->configure(geometry);
    });
    connect(surface, &WXWaylandSurface::bypassManagerChanged, this, [this, safeXw]() {
        if (!safeXw || safeXw->isBypassManager()) {
            return;
        }
        removeXWaylandOverlayInternal(safeXw.data());
        registerManagedToplevel(safeXw.data(), true);
    });
    connect(surface, &WXWaylandSurface::aboutToDissociate, this, [this, surface]() {
        removeXWaylandOverlayInternal(surface);
    });
    connect(surface, &WToplevelSurface::beforeDestroy, this, [this, surface]() {
        removeXWaylandOverlayInternal(surface);
    });
    connect(surface, &QObject::destroyed, this, [this, surface]() {
        removeXWaylandOverlayInternal(surface);
    });

    qInfo() << "[SGE-WAYLIB] XWayland override_redirect added:" << surface->geometry();
    Q_EMIT xwaylandOverlaysChanged();
}

void WaylibSurfaceAdapter::removeXWaylandOverlayInternal(WXWaylandSurface *surface) {
    const int row = m_xwaylandOverlayModel->indexOf(surface);
    if (row < 0) {
        return;
    }
    if (surface) {
        surface->disconnect(this);
    }
    m_xwaylandOverlayModel->removeRowAt(row);
    Q_EMIT xwaylandOverlaysChanged();
}

void WaylibSurfaceAdapter::registerManagedToplevel(WToplevelSurface *surface, bool isXWayland) {
    if (!surface || m_model->indexOf(surface) >= 0) {
        return;
    }

    WaylibSurfaceListModel::Entry entry;
    entry.surfaceId = ++m_nextSurfaceId;
    entry.shellSurface = surface;
    entry.zOrder = ++m_nextZOrder;
    entry.isXWayland = isXWayland;
    if (auto *ws = WorkspaceManagerService::instance()) {
        entry.workspaceIndex = qBound(0, ws->currentWorkspace(), qMax(0, ws->totalWorkspaces() - 1));
    } else {
        entry.workspaceIndex = 0;
    }
    entry.minimized = surface->isMinimized();
    entry.maximized = surface->isMaximized();
    entry.activated = false;
    m_model->appendEntry(entry);

    QPointer<WToplevelSurface> safeSurface(surface);

    connect(surface, &WToplevelSurface::surfaceChanged, this, [this, safeSurface]() {
        if (!safeSurface) {
            return;
        }
        const int row = m_model->indexOf(safeSurface.data());
        if (row >= 0) {
            m_model->notifyRowChanged(row, {WaylibSurfaceListModel::SurfaceRole});
        }
        if (safeSurface->surface() && m_outputAdapter && m_outputAdapter->primaryOutput()) {
            safeSurface->surface()->enterOutput(m_outputAdapter->primaryOutput());
        }
        if (m_activeSurface.data() == safeSurface.data()) {
            syncSeatFocus(safeSurface.data());
        }
    });

    connect(surface, &WToplevelSurface::titleChanged, this, [this, safeSurface]() {
        if (!safeSurface) {
            return;
        }
        const int row = m_model->indexOf(safeSurface.data());
        if (row < 0) {
            return;
        }
        m_model->notifyRowChanged(row, {WaylibSurfaceListModel::TitleRole});
        Q_EMIT titleChanged(safeSurface.data(), safeSurface->title());
        if (m_activeSurface.data() == safeSurface.data()) {
            Q_EMIT activeSurfaceChanged();
        }
    });

    connect(surface, &WToplevelSurface::appIdChanged, this, [this, safeSurface]() {
        if (!safeSurface) {
            return;
        }
        const int row = m_model->indexOf(safeSurface.data());
        if (row < 0) {
            return;
        }
        m_model->notifyRowChanged(row, {WaylibSurfaceListModel::AppIdRole});
        Q_EMIT appIdChanged(safeSurface.data(), safeSurface->appId());
        if (m_activeSurface.data() == safeSurface.data()) {
            Q_EMIT activeSurfaceChanged();
            Q_EMIT surfacesChanged();
        }
    });

    connect(surface, &WToplevelSurface::activateChanged, this, [this, safeSurface]() {
        if (!safeSurface) {
            return;
        }
        const int row = m_model->indexOf(safeSurface.data());
        if (auto *entryPtr = m_model->entryAt(row)) {
            entryPtr->activated = safeSurface->isActivated() || (m_activeSurface.data() == safeSurface.data());
            m_model->notifyRowChanged(row, {WaylibSurfaceListModel::ActivatedRole});
        }
    });

    connect(surface, &WToplevelSurface::maximizeChanged, this, [this, safeSurface]() {
        if (!safeSurface) {
            return;
        }
        const int row = m_model->indexOf(safeSurface.data());
        if (auto *entryPtr = m_model->entryAt(row)) {
            entryPtr->maximized = safeSurface->isMaximized();
            m_model->notifyRowChanged(row, {WaylibSurfaceListModel::MaximizedRole});
            Q_EMIT maximizedStateChanged();
        }
    });

    connect(surface, &WToplevelSurface::minimizeChanged, this, [this, safeSurface]() {
        if (!safeSurface) {
            return;
        }
        const int row = m_model->indexOf(safeSurface.data());
        if (auto *entryPtr = m_model->entryAt(row)) {
            entryPtr->minimized = safeSurface->isMinimized();
            m_model->notifyRowChanged(row, {WaylibSurfaceListModel::MinimizedRole});
            Q_EMIT maximizedStateChanged();
        }
    });

    connect(surface, &WToplevelSurface::requestMaximize, this, [this, safeSurface]() {
        if (!safeSurface) {
            return;
        }
        const int row = m_model->indexOf(safeSurface.data());
        if (auto *entryPtr = m_model->entryAt(row)) {
            if (!entryPtr->maximized) {
                toggleMaximize(safeSurface.data());
            }
        }
    });

    connect(surface, &WToplevelSurface::requestCancelMaximize, this, [this, safeSurface]() {
        if (!safeSurface) {
            return;
        }
        const int row = m_model->indexOf(safeSurface.data());
        if (auto *entryPtr = m_model->entryAt(row)) {
            if (entryPtr->maximized) {
                toggleMaximize(safeSurface.data());
            }
        }
    });

    connect(surface, &WToplevelSurface::requestMinimize, this, [this, safeSurface]() {
        if (!safeSurface) {
            return;
        }
        const int row = m_model->indexOf(safeSurface.data());
        if (auto *entryPtr = m_model->entryAt(row)) {
            if (!entryPtr->minimized) {
                toggleMinimize(safeSurface.data());
            }
        }
    });

    connect(surface, &WToplevelSurface::requestMove, this, [this, safeSurface](WSeat *, quint32) {
        if (!safeSurface) {
            return;
        }
        activateSurface(safeSurface.data());
        Q_EMIT moveRequested(safeSurface.data());
    });

    connect(surface, &WToplevelSurface::requestResize, this, [this, safeSurface](WSeat *, Qt::Edges edges, quint32) {
        if (!safeSurface) {
            return;
        }
        activateSurface(safeSurface.data());
        Q_EMIT resizeRequested(safeSurface.data(), static_cast<int>(edges));
    });

    connect(surface, &WToplevelSurface::beforeDestroy, this, [this, surface]() {
        removeSurfaceInternal(surface, true);
    });

    connect(surface, &QObject::destroyed, this, [this, surface]() {
        removeSurfaceInternal(surface, false);
    });

    if (auto *xw = qobject_cast<WXWaylandSurface *>(surface)) {
        QPointer<WXWaylandSurface> safeXw(xw);
        connect(xw, &WXWaylandSurface::requestActivate, this, [this, safeXw]() {
            if (safeXw) {
                activateSurface(safeXw.data());
            }
        });
        connect(xw, &WXWaylandSurface::requestConfigure,
                this, [this, safeXw](QRect geometry, WXWaylandSurface::ConfigureFlags flags) {
            if (!safeXw) {
                return;
            }
            const int row = m_model->indexOf(safeXw.data());
            if (const auto *entryPtr = m_model->entryAt(row)) {
                if (entryPtr->maximized) {
                    return;
                }
            }
            QRect nextGeom = safeXw->geometry();
            if (flags.testFlag(WXWaylandSurface::XCB_CONFIG_WINDOW_X)) {
                nextGeom.moveLeft(geometry.x());
            }
            if (flags.testFlag(WXWaylandSurface::XCB_CONFIG_WINDOW_Y)) {
                nextGeom.moveTop(geometry.y());
            }
            if (flags.testFlag(WXWaylandSurface::XCB_CONFIG_WINDOW_WIDTH)) {
                nextGeom.setWidth(qMax(1, geometry.width()));
            }
            if (flags.testFlag(WXWaylandSurface::XCB_CONFIG_WINDOW_HEIGHT)) {
                nextGeom.setHeight(qMax(1, geometry.height()));
            }
            safeXw->configure(nextGeom);
        });
        connect(xw, &WXWaylandSurface::bypassManagerChanged, this, [this, safeXw]() {
            if (!safeXw || !safeXw->isBypassManager()) {
                return;
            }
            removeSurfaceInternal(safeXw.data(), true);
            registerXWaylandOverlay(safeXw.data());
        });
        connect(xw, &WXWaylandSurface::aboutToDissociate, this, [this, xw]() {
            removeSurfaceInternal(xw, true);
        });
    }

    qInfo() << (isXWayland ? "[SGE-WAYLIB] XWayland toplevel added:" : "[SGE-WAYLIB] XDG toplevel added:")
            << surface->title() << "appId=" << surface->appId();
    if (surface->surface() && m_outputAdapter && m_outputAdapter->primaryOutput()) {
        surface->surface()->enterOutput(m_outputAdapter->primaryOutput());
    }
    Q_EMIT surfaceAdded(surface);
    activateSurface(surface);
}

void WaylibSurfaceAdapter::onPopupAdded(WXdgPopupSurface *popup) {
    if (!popup || m_popupModel->indexOf(popup) >= 0) {
        return;
    }

    WaylibPopupListModel::Entry entry;
    entry.popupSurface = popup;
    m_popupModel->appendEntry(entry);
    if (popup->surface() && m_outputAdapter && m_outputAdapter->primaryOutput()) {
        popup->surface()->enterOutput(m_outputAdapter->primaryOutput());
    }

    QPointer<WXdgPopupSurface> safePopup(popup);
    connect(popup, &WXdgPopupSurface::reposition, this, [this, safePopup]() {
        if (!safePopup) {
            return;
        }
        const int row = m_popupModel->indexOf(safePopup.data());
        if (row >= 0) {
            m_popupModel->notifyRowChanged(row, {
                WaylibPopupListModel::PopupXRole,
                WaylibPopupListModel::PopupYRole
            });
        }
    });
    connect(popup, &WToplevelSurface::beforeDestroy, this, [this, popup]() {
        removePopupInternal(popup, true);
    });
    connect(popup, &QObject::destroyed, this, [this, popup]() {
        removePopupInternal(popup, false);
    });

    Q_EMIT popupAdded(popup);
    Q_EMIT popupsChanged();
}

void WaylibSurfaceAdapter::onPopupRemoved(WXdgPopupSurface *popup) {
    removePopupInternal(popup, true);
}

void WaylibSurfaceAdapter::removePopupInternal(WXdgPopupSurface *popup, bool emitRemoved) {
    const int row = m_popupModel->indexOf(popup);
    if (row < 0) {
        return;
    }
    if (emitRemoved && popup) {
        popup->disconnect(this);
    }
    m_popupModel->removeRowAt(row);
    if (emitRemoved) {
        Q_EMIT popupRemoved(popup);
    }
    Q_EMIT popupsChanged();
}

void WaylibSurfaceAdapter::removeSurfaceInternal(WToplevelSurface *surface, bool emitRemoved) {
    const int row = m_model->indexOf(surface);
    if (row < 0) {
        return;
    }

    const QString title = emitRemoved && surface ? surface->title() : QString();
    if (emitRemoved && surface) {
        surface->disconnect(this);
    }

    const bool wasActive = (m_activeSurface.data() == surface);
    m_model->removeRowAt(row);
    Q_EMIT maximizedStateChanged();

    if (wasActive) {
        m_activeSurface.clear();
        WToplevelSurface *next = topVisibleSurface();
        if (next) {
            activateSurface(next);
        } else {
            syncSeatFocus(nullptr);
            Q_EMIT activeSurfaceChanged();
        }
    }

    if (emitRemoved) {
        qInfo() << "[SGE-WAYLIB] Toplevel removed:" << title;
        Q_EMIT surfaceRemoved(surface);
    }
    Q_EMIT surfacesChanged();
}

WToplevelSurface *WaylibSurfaceAdapter::topVisibleSurfaceForWorkspace(
    int workspaceIndex,
    WToplevelSurface *exclude) const {
    WToplevelSurface *best = nullptr;
    int bestZ = -1;
    const auto &entries = m_model->entries();
    for (const auto &entry : entries) {
        WToplevelSurface *candidate = entry.shellSurface.data();
        if (!candidate || candidate == exclude || entry.minimized || entry.workspaceIndex != workspaceIndex) {
            continue;
        }
        if (entry.zOrder > bestZ) {
            bestZ = entry.zOrder;
            best = candidate;
        }
    }
    return best;
}

WToplevelSurface *WaylibSurfaceAdapter::topVisibleSurface(WToplevelSurface *exclude) const {
    const int activeWs = WorkspaceManagerService::instance()
                             ? WorkspaceManagerService::instance()->currentWorkspace()
                             : 0;
    if (WToplevelSurface *inWs = topVisibleSurfaceForWorkspace(activeWs, exclude)) {
        return inWs;
    }
    WToplevelSurface *best = nullptr;
    int bestZ = -1;
    const auto &entries = m_model->entries();
    for (const auto &entry : entries) {
        WToplevelSurface *candidate = entry.shellSurface.data();
        if (!candidate || candidate == exclude || entry.minimized) {
            continue;
        }
        if (entry.zOrder > bestZ) {
            bestZ = entry.zOrder;
            best = candidate;
        }
    }
    return best;
}

void WaylibSurfaceAdapter::syncSeatFocus(WToplevelSurface *surface) {
    if (!m_seat || !m_seat->handle()) {
        return;
    }
    if (surface && surface->surface()) {
        m_seat->setKeyboardFocusSurface(surface->surface());
    } else {
        m_seat->clearKeyboardFocusSurface();
    }
}

} // namespace Systalia::Compositor::WaylibBackend
