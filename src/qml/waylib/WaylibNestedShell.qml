import QtQuick
import QtQuick.Layouts
import Waylib.Server
import Systalia.Engine
import Systalia.System 1.0
import "qrc:/qt/qml/Systalia/Engine/src/qml/graphics/v2" as GfxV2

Item {
    id: root
    required property var compositorAdapter
    readonly property alias renderWindow: renderWindow
    readonly property bool filesWindowMaximized: compositorAdapter && compositorAdapter.surfaceAdapter
        ? compositorAdapter.surfaceAdapter.filesWindowMaximized : false
    readonly property int filesWindowWorkspace: compositorAdapter && compositorAdapter.surfaceAdapter
        ? compositorAdapter.surfaceAdapter.filesWindowWorkspace : 0
    readonly property bool materialWindowMaximized: compositorAdapter && compositorAdapter.surfaceAdapter
        ? compositorAdapter.surfaceAdapter.materialWindowMaximized : false
    readonly property int materialWindowWorkspace: compositorAdapter && compositorAdapter.surfaceAdapter
        ? compositorAdapter.surfaceAdapter.materialWindowWorkspace : 0
    property var orderedClientFrames: []
    readonly property int maxClientStages: 6
    readonly property int neededClientBackdropStages: Math.min(Math.max(0, orderedClientFrames.length - 1), maxClientStages)
    readonly property bool hasMaximizedWindowInActiveWorkspace: compositorAdapter && compositorAdapter.surfaceAdapter
        ? compositorAdapter.surfaceAdapter.hasMaximizedWindowInActiveWorkspace : false

    property real filesWorkspaceOffsetX: (filesWindowWorkspace - WorkspaceManager.currentWorkspace) * renderWindow.width
    Behavior on filesWorkspaceOffsetX {
        enabled: !materialWindow.opticalSurface.prefersReducedMotion
        NumberAnimation { duration: 320; easing.type: Easing.OutCubic }
    }

    property real materialWorkspaceOffsetX: (materialWindowWorkspace - WorkspaceManager.currentWorkspace) * renderWindow.width
    Behavior on materialWorkspaceOffsetX {
        enabled: !materialWindow.opticalSurface.prefersReducedMotion
        NumberAnimation { duration: 320; easing.type: Easing.OutCubic }
    }

    Component.onCompleted: {
        if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
            root.compositorAdapter.surfaceAdapter.initializeInternalWindows(
                renderWindow.width, clientLayer.width, clientLayer.height)
        }
        WorkspaceManager.setWindowWorkspace(filesWindow, filesWindowWorkspace)
        WorkspaceManager.setWindowWorkspace(materialWindow, materialWindowWorkspace)
    }

    component ShellResizeHandles: Item {
        id: handles
        required property Item targetWindow
        required property string windowKey
        property real minimumWidth: 520
        property real minimumHeight: 400
        WaylibWindowController { id: resizeCtrl }
        anchors.fill: parent
        z: 1000
        visible: enabled
        function begin(edges, point) {
            root.bringInternalWindowToFront(targetWindow)
            resizeCtrl.beginResize(edges, point,
                                   Qt.rect(targetWindow.x, targetWindow.y, targetWindow.width, targetWindow.height),
                                   0, 0)
            if (root.compositorAdapter) {
                root.compositorAdapter.compositorCursorOverride = resizeCtrl.cursorKeyForEdges(edges)
            }
        }
        function move(edges, point) {
            const nextRect = resizeCtrl.updateResize(
                point, Qt.size(minimumWidth, minimumHeight), Qt.size(0, 0), 0, 0)
            if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
                root.compositorAdapter.surfaceAdapter.setInternalWindowGeometry(windowKey, nextRect)
            }
        }
        function finish() {
            resizeCtrl.finishResize()
            if (root.compositorAdapter) {
                root.compositorAdapter.compositorCursorOverride = ""
            }
        }
        Repeater {
            model: [
                { name: "top", edges: Qt.TopEdge, cursor: Qt.SizeVerCursor },
                { name: "bottom", edges: Qt.BottomEdge, cursor: Qt.SizeVerCursor },
                { name: "left", edges: Qt.LeftEdge, cursor: Qt.SizeHorCursor },
                { name: "right", edges: Qt.RightEdge, cursor: Qt.SizeHorCursor },
                { name: "topLeft", edges: Qt.TopEdge | Qt.LeftEdge, cursor: Qt.SizeFDiagCursor },
                { name: "bottomRight", edges: Qt.BottomEdge | Qt.RightEdge, cursor: Qt.SizeFDiagCursor },
                { name: "topRight", edges: Qt.TopEdge | Qt.RightEdge, cursor: Qt.SizeBDiagCursor },
                { name: "bottomLeft", edges: Qt.BottomEdge | Qt.LeftEdge, cursor: Qt.SizeBDiagCursor }
            ]
            MouseArea {
                required property var modelData
                readonly property bool horizontal: (modelData.edges & (Qt.LeftEdge | Qt.RightEdge)) !== 0
                readonly property bool vertical: (modelData.edges & (Qt.TopEdge | Qt.BottomEdge)) !== 0
                objectName: "internalResize_" + modelData.name
                z: horizontal && vertical ? 1 : 0
                x: (modelData.edges & Qt.RightEdge) ? handles.width - width : (horizontal ? 0 : 8)
                y: (modelData.edges & Qt.BottomEdge) ? handles.height - height : (vertical ? 0 : 8)
                width: horizontal ? 8 : Math.max(0, handles.width - 16)
                height: vertical ? 8 : Math.max(0, handles.height - 16)
                hoverEnabled: true
                cursorShape: modelData.cursor
                acceptedButtons: Qt.LeftButton
                preventStealing: true
                onContainsMouseChanged: {
                    if (!root.compositorAdapter) {
                        return
                    }
                    const key = resizeCtrl.cursorKeyForEdges(modelData.edges)
                    if (containsMouse) {
                        root.compositorAdapter.hoveredCursorKey = key
                    } else if (root.compositorAdapter.hoveredCursorKey === key) {
                        root.compositorAdapter.hoveredCursorKey = ""
                    }
                }
                onPressed: mouse => handles.begin(modelData.edges, mapToItem(handles.targetWindow.parent, mouse.x, mouse.y))
                onPositionChanged: mouse => {
                    if (pressed) handles.move(modelData.edges, mapToItem(handles.targetWindow.parent, mouse.x, mouse.y))
                }
                onReleased: handles.finish()
                onCanceled: handles.finish()
            }
        }
    }

    function rebuildOrderedClientFrames() {
        if (!root.compositorAdapter || !root.compositorAdapter.surfaceAdapter) {
            orderedClientFrames = []
            return
        }
        const orderedSurfaces = root.compositorAdapter.surfaceAdapter.orderedClientSurfaces
        let list = []
        for (let s = 0; s < orderedSurfaces.length; ++s) {
            const targetSurf = orderedSurfaces[s]
            for (let i = 0; i < surfaceRepeater.count; ++i) {
                const item = surfaceRepeater.itemAt(i)
                if (item && item.visible && item.windowShellSurface === targetSurf) {
                    list.push(item)
                    break
                }
            }
        }
        orderedClientFrames = list
    }

    function backdropForClientFrame(frameItem) {
        const idx = orderedClientFrames.indexOf(frameItem)
        if (idx <= 0) {
            return wallpaperOnlyBackdropSource
        }
        const stageIdx = Math.min(idx - 1, maxClientStages - 1)
        const stageItem = clientStageRepeater.itemAt(stageIdx)
        return (stageItem && stageItem.stageActive) ? stageItem.stageGrab : wallpaperOnlyBackdropSource
    }

    function launchDesktopApp(candidates, label) {
        for (let i = 0; i < candidates.length; ++i) {
            if (ProcessLauncher.launch(candidates[i])) {
                return true
            }
        }
        console.warn("[SGE-WAYLIB] Nenhum executável disponível para " + label + ":", candidates.join(", "))
        return false
    }

    function bringInternalWindowToFront(win) {
        if (!win || !root.compositorAdapter || !root.compositorAdapter.surfaceAdapter) {
            return
        }
        root.compositorAdapter.surfaceAdapter.raiseInternalWindow(win === filesWindow ? "files" : "material")
        controlCenter.close()
        flowMenu.close()
    }

    function raiseFileWindow() {
        if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
            root.compositorAdapter.surfaceAdapter.raiseInternalWindow("files")
        }
        controlCenter.close()
        flowMenu.close()
        filesWindow.forceActiveFocus()
    }

    function minimizeFileWindow() {
        if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
            root.compositorAdapter.surfaceAdapter.minimizeInternalWindow("files")
        }
    }

    function closeFileWindow() {
        if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
            root.compositorAdapter.surfaceAdapter.closeInternalWindow("files")
        }
    }

    function toggleFileWindowMaximized() {
        if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
            root.compositorAdapter.surfaceAdapter.toggleInternalWindowMaximized(
                "files", renderWindow.width, renderWindow.height)
        }
    }

    function raiseMaterialWindow() {
        if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
            root.compositorAdapter.surfaceAdapter.raiseInternalWindow("material")
        }
        controlCenter.close()
        flowMenu.close()
        materialWindow.forceActiveFocus()
    }

    function minimizeMaterialWindow() {
        if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
            root.compositorAdapter.surfaceAdapter.minimizeInternalWindow("material")
        }
    }

    function closeMaterialWindow() {
        if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
            root.compositorAdapter.surfaceAdapter.closeInternalWindow("material")
        }
    }

    function toggleMaterialWindowMaximized() {
        if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
            root.compositorAdapter.surfaceAdapter.toggleInternalWindowMaximized(
                "material", renderWindow.width, renderWindow.height)
        }
    }

    Connections {
        target: root.compositorAdapter ? root.compositorAdapter.surfaceAdapter : null
        ignoreUnknownSignals: true
        function onActiveSurfaceChanged() { Qt.callLater(root.rebuildOrderedClientFrames) }
        function onSurfacesChanged() { Qt.callLater(root.rebuildOrderedClientFrames) }
    }

    Connections {
        target: WorkspaceManager
        function onCurrentWorkspaceChanged() {
            Qt.callLater(root.rebuildOrderedClientFrames)
        }
    }

    Connections {
        target: root.compositorAdapter ? root.compositorAdapter.surfaceAdapter : null
        ignoreUnknownSignals: true
        function onInternalWindowsChanged() {
            const sa = root.compositorAdapter ? root.compositorAdapter.surfaceAdapter : null
            if (!sa) return
            filesWindow.x = sa.filesWindowGeometry.x
            filesWindow.y = sa.filesWindowGeometry.y
            filesWindow.width = sa.filesWindowGeometry.width
            filesWindow.height = sa.filesWindowGeometry.height
            materialWindow.x = sa.materialWindowGeometry.x
            materialWindow.y = sa.materialWindowGeometry.y
            materialWindow.width = sa.materialWindowGeometry.width
            materialWindow.height = sa.materialWindowGeometry.height
        }
    }

    Connections {
        target: ProcessLauncher
        function onProcessStarted() {
            if (root.compositorAdapter && root.compositorAdapter.compositorCursorOverride.length === 0) {
                root.compositorAdapter.compositorCursorOverride = "busy"
                busyCursorTimer.restart()
            }
        }
    }

    Timer {
        id: busyCursorTimer
        interval: 900
        repeat: false
        onTriggered: {
            if (root.compositorAdapter && root.compositorAdapter.compositorCursorOverride === "busy") {
                root.compositorAdapter.compositorCursorOverride = ""
            }
        }
    }

    OutputRenderWindow {
        id: renderWindow
        objectName: "waylibOutputRenderWindow"
        width: 1280
        height: 760
        visible: true

        Component.onCompleted: SystemTelemetry.attachWindow(renderWindow)
        onRenderEnd: SystemTelemetry.recordFrame()
        onWidthChanged: {
            if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
                root.compositorAdapter.surfaceAdapter.updateDesktopSizeForInternalWindows(
                    renderWindow.width, renderWindow.height)
            }
        }
        onHeightChanged: {
            if (root.compositorAdapter && root.compositorAdapter.surfaceAdapter) {
                root.compositorAdapter.surfaceAdapter.updateDesktopSizeForInternalWindows(
                    renderWindow.width, renderWindow.height)
            }
        }

        // Outputs Waylib (nested ou headless)
        Row {
            id: outputsContainer
            anchors.fill: parent
            z: 0

            DynamicCreatorComponent {
                creator: root.compositorAdapter.outputAdapter.outputCreator

                OutputItem {
                    id: outputItem
                    required property WaylandOutput waylandOutput
                    output: waylandOutput
                    devicePixelRatio: waylandOutput.scale
                    layout: root.compositorAdapter.outputAdapter.outputLayout
                    width: Math.max(renderWindow.width, waylandOutput.size.width / Math.max(1.0, waylandOutput.scale))
                    height: Math.max(renderWindow.height, waylandOutput.size.height / Math.max(1.0, waylandOutput.scale))

                    OutputViewport {
                        id: outputViewport
                        objectName: "waylibOutputViewport"
                        anchors.fill: parent
                        output: waylandOutput
                        devicePixelRatio: parent.devicePixelRatio
                        live: true
                    }
                }
            }
        }

        // Superfícies declarativas para saídas secundárias hotplugged (multi-output)
        Repeater {
            id: secondaryOutputsRepeater
            model: root.compositorAdapter && root.compositorAdapter.outputAdapter
                   ? root.compositorAdapter.outputAdapter.outputModel
                   : null

            delegate: Item {
                id: secondaryOutputSurface
                objectName: "waylibSecondaryOutputSurface"
                required property var output
                required property string name
                required property int outputWidth
                required property int outputHeight
                required property real outputScale
                required property int outputX
                required property int outputY
                required property bool isPrimary

                visible: !isPrimary
                x: secondaryOutputSurface.outputX
                y: secondaryOutputSurface.outputY
                width: secondaryOutputSurface.outputWidth
                height: secondaryOutputSurface.outputHeight
                z: 5

                Rectangle {
                    anchors.fill: parent
                    color: ValoTheme.primitiveNavy950
                    visible: !secondaryOutputSurface.isPrimary
                }
            }
        }

        // 1. Camada de conteúdo capturável (Wallpaper real + Janelas Wayland XDG)
        Item {
            id: desktopContentLayer
            objectName: "desktopContentLayer"
            anchors.fill: parent
            z: 10

            // Wallpaper oficial VALO oceânico
            Item {
                id: valoWallpaper
                objectName: "waylibWallpaper"
                anchors.fill: parent

                Rectangle {
                    anchors.fill: parent
                    color: ValoTheme.primitiveNavy950
                }

                Image {
                    id: wallpaperImage
                    objectName: "waylibWallpaperImage"
                    anchors.fill: parent
                    source: "qrc:/qt/qml/Systalia/Engine/src/qml/assets/figma/valo-ocean-atmosphere.svg"
                    sourceSize: Qt.size(
                        Math.max(1, Math.round(renderWindow.width * renderWindow.devicePixelRatio)),
                        Math.max(1, Math.round(renderWindow.height * renderWindow.devicePixelRatio)))
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: true
                    smooth: true
                    mipmap: true
                    visible: status === Image.Ready
                }
            }

            // Fonte de backdrop exclusiva do wallpaper (base da cadeia acíclica de clientes)
            ShaderEffectSource {
                id: wallpaperOnlyBackdropSource
                objectName: "waylibWallpaperBackdropSource"
                anchors.fill: valoWallpaper
                sourceItem: valoWallpaper
                textureSize: Qt.size(
                    Math.max(1, Math.round(valoWallpaper.width * renderWindow.devicePixelRatio)),
                    Math.max(1, Math.round(valoWallpaper.height * renderWindow.devicePixelRatio)))
                live: true
                hideSource: false
                visible: true
                opacity: 0.0
                z: -100
                recursive: false
                format: ShaderEffectSource.RGBA8
            }

            // Área útil (workarea) para janelas Wayland clientes XDG (sem clip para deslize livre sob TopBar/Dock)
            Item {
                id: clientLayer
                objectName: "waylibClientLayer"
                anchors.fill: parent
                anchors.topMargin: 60
                anchors.bottomMargin: root.hasMaximizedWindowInActiveWorkspace ? 8 : (valoDock.height + 24)
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                clip: false

                Repeater {
                    id: surfaceRepeater
                    model: root.compositorAdapter.surfaceAdapter.windowModel
                    onItemAdded: Qt.callLater(root.rebuildOrderedClientFrames)
                    onItemRemoved: Qt.callLater(root.rebuildOrderedClientFrames)

                    delegate: WaylibWindowFrame {
                        id: clientFrameDelegate
                        required property var surface
                        required property var shellSurface
                        required property string title
                        required property string appId
                        required property bool activated
                        required property bool minimized
                        required property bool maximized
                        required property bool isXWayland
                        required property int zOrder
                        required property int workspaceIndex
                        required property int index

                        compositorAdapter: root.compositorAdapter
                        surfaceAdapter: root.compositorAdapter.surfaceAdapter
                        outputLayout: root.compositorAdapter.outputAdapter.outputLayout
                        backdropSource: root.backdropForClientFrame(clientFrameDelegate)
                        blurProfile: materialWindow.materialActive ? materialWindow.blurProfile : 0
                        userHighContrast: materialWindow.opticalSurface.highContrast
                        userPrefersReducedMotion: materialWindow.opticalSurface.prefersReducedMotion
                        refractiveIndex: materialWindow.refractiveIndex
                        effectiveDispersion: materialWindow.effectiveDispersion
                        caustics: materialWindow.caustics
                        slant: materialWindow.surfaceSlant
                        cornerRadius: materialWindow.cornerRadius
                        animationTime: 0.0
                        isXWaylandClient: clientFrameDelegate.isXWayland
                        waylandSurface: surface
                        windowShellSurface: shellSurface
                        windowTitle: title
                        windowAppId: appId
                        isActive: activated
                        isMinimized: minimized
                        isMaximized: maximized
                        windowZOrder: zOrder
                        windowIndex: index
                        workspaceIndex: clientFrameDelegate.workspaceIndex
                        activeWorkspace: WorkspaceManager.currentWorkspace
                        workspaceTransitioning: WorkspaceManager.isTransitioning
                        desktopWidth: renderWindow.width
                        desktopHeight: renderWindow.height
                        layerOriginX: clientLayer.x
                        layerOriginY: clientLayer.y
                        workAreaWidth: clientLayer.width
                        workAreaHeight: clientLayer.height
                        Component.onCompleted: {
                            WorkspaceManager.setWindowWorkspace(clientFrameDelegate, clientFrameDelegate.workspaceIndex)
                        }
                        onWorkspaceIndexChanged: {
                            WorkspaceManager.setWindowWorkspace(clientFrameDelegate, clientFrameDelegate.workspaceIndex)
                            Qt.callLater(root.rebuildOrderedClientFrames)
                        }
                        onWindowZOrderChanged: Qt.callLater(root.rebuildOrderedClientFrames)
                        onVisibleChanged: Qt.callLater(root.rebuildOrderedClientFrames)
                    }
                }
            }
        }

        // Cadeia acíclica offscreen para transparência entre janelas clientes Wayland (fora de desktopContentLayer)
        Item {
            id: clientBackdropPool
            objectName: "waylibClientBackdropPool"
            anchors.fill: desktopContentLayer
            visible: false

            Repeater {
                id: clientStageRepeater
                model: root.neededClientBackdropStages

                Item {
                    id: stageItem
                    required property int index
                    readonly property Item prevSource: index === 0
                        ? wallpaperOnlyBackdropSource
                        : clientStageRepeater.itemAt(index - 1).stageGrab
                    readonly property Item lowerFrame: (index < root.orderedClientFrames.length)
                        ? root.orderedClientFrames[index] : null
                    readonly property bool stageActive: lowerFrame !== null && root.orderedClientFrames.length > (index + 1)
                    readonly property point framePos: lowerFrame
                        ? lowerFrame.mapToItem(desktopContentLayer, 0, 0) : Qt.point(0, 0)
                    readonly property alias stageGrab: stageGrabItem
                    anchors.fill: parent

                    Item {
                        id: stageComposition
                        anchors.fill: parent

                        ShaderEffect {
                            anchors.fill: parent
                            property var source: stageItem.prevSource
                            fragmentShader: "qrc:/shaders/v2/valo_backdrop_copy.frag.qsb"
                        }

                        ShaderEffectSource {
                            anchors.fill: parent
                            sourceRect: Qt.rect(-stageItem.framePos.x, -stageItem.framePos.y,
                                                stageItem.width, stageItem.height)
                            sourceItem: stageItem.stageActive ? stageItem.lowerFrame : null
                            opacity: stageItem.lowerFrame ? stageItem.lowerFrame.opacity : 0.0
                            textureSize: Qt.size(
                                Math.max(1, Math.round(stageItem.width * renderWindow.devicePixelRatio)),
                                Math.max(1, Math.round(stageItem.height * renderWindow.devicePixelRatio)))
                            live: stageItem.stageActive
                            recursive: false
                            hideSource: false
                        }
                    }

                    ShaderEffectSource {
                        id: stageGrabItem
                        anchors.fill: parent
                        sourceItem: stageItem.stageActive ? stageComposition : null
                        textureSize: Qt.size(
                            Math.max(1, Math.round(stageItem.width * renderWindow.devicePixelRatio)),
                            Math.max(1, Math.round(stageItem.height * renderWindow.devicePixelRatio)))
                        live: stageItem.stageActive
                        recursive: false
                        hideSource: false
                    }
                }
            }
        }

        // Fonte real do backdrop (captura wallpaper + janelas clientes, sem chrome/vidro)
        ShaderEffectSource {
            id: desktopBackdropSource
            objectName: "waylibDesktopBackdropSource"
            anchors.fill: desktopContentLayer
            sourceItem: desktopContentLayer
            textureSize: Qt.size(
                Math.max(1, Math.round(desktopContentLayer.width * renderWindow.devicePixelRatio)),
                Math.max(1, Math.round(desktopContentLayer.height * renderWindow.devicePixelRatio)))
            live: true
            hideSource: false
            visible: true
            opacity: 0.0
            z: -100
            recursive: false
            format: ShaderEffectSource.RGBA8
        }

        // Transparência real entre janelas internas (Files + Systalia Control Center) acima de desktopBackdropSource
        GfxV2.ValoInternalWindowBackdropV2 {
            id: internalWindowBackdrop
            objectName: "waylibInternalWindowBackdropV2"
            anchors.fill: parent
            firstWindow: filesWindow
            secondWindow: materialWindow
            wallpaperSource: desktopBackdropSource
            devicePixelRatio: renderWindow.devicePixelRatio
            enabledForWorkspace: true
            externalClientsPresent: false
        }

        // 2. Janelas internas da shell (Files + Systalia Control Center) — sempre abaixo de TopBar/Dock
        Item {
            id: internalWindowsLayer
            objectName: "waylibInternalWindowsLayer"
            anchors.fill: parent
            z: 40

            SystaliaFilesWindowV2 {
                id: filesWindow
                objectName: "waylibFilesWindowV2"
                windowOpen: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.filesWindowOpen : false
                visible: windowOpen && (root.filesWindowWorkspace === WorkspaceManager.currentWorkspace || WorkspaceManager.isTransitioning)
                x: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.filesWindowGeometry.x : 48
                y: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.filesWindowGeometry.y : 68
                width: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.filesWindowGeometry.width : 701
                height: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.filesWindowGeometry.height : 534
                z: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.filesWindowZOrder : 31
                blurProfile: materialWindow.materialActive ? materialWindow.blurProfile : 0
                backdropSource: internalWindowBackdrop.sourceFor(filesWindow)
                screenResolution: Qt.vector2d(renderWindow.width * renderWindow.devicePixelRatio,
                                              renderWindow.height * renderWindow.devicePixelRatio)
                animationTime: 0.0
                refractiveIndex: materialWindow.refractiveIndex
                dispersion: materialWindow.effectiveDispersion
                caustics: materialWindow.caustics
                surfaceOpacity: materialWindow.surfaceOpacity
                surfaceSlant: materialWindow.surfaceSlant
                cornerRadius: materialWindow.cornerRadius
                materialActive: materialWindow.materialActive
                controller: root
                transform: Translate { x: root.filesWorkspaceOffsetX }
                onYChanged: {
                    const maxY = Math.max(0, renderWindow.height - 40)
                    if (y < -12) y = -12
                    else if (y > maxY) y = maxY
                }
            }

            ShellResizeHandles {
                objectName: "waylibFilesResizeHandles"
                parent: filesWindow
                targetWindow: filesWindow
                windowKey: "files"
                minimumWidth: 520
                minimumHeight: 400
                enabled: filesWindow.visible && !root.filesWindowMaximized && filesWindow.snapState === 0
            }

            SystaliaMaterialWindow {
                id: materialWindow
                objectName: "waylibMaterialWindow"
                windowOpen: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.materialWindowOpen : false
                visible: windowOpen && (root.materialWindowWorkspace === WorkspaceManager.currentWorkspace || WorkspaceManager.isTransitioning)
                x: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.materialWindowGeometry.x : 520
                y: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.materialWindowGeometry.y : 68
                width: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.materialWindowGeometry.width : 700
                height: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.materialWindowGeometry.height : 534
                z: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                    ? root.compositorAdapter.surfaceAdapter.materialWindowZOrder : 32
                blurProfile: 1
                backdropSource: internalWindowBackdrop.sourceFor(materialWindow)
                screenResolution: Qt.vector2d(renderWindow.width * renderWindow.devicePixelRatio,
                                              renderWindow.height * renderWindow.devicePixelRatio)
                animationTime: 0.0
                controller: root
                transform: Translate { x: root.materialWorkspaceOffsetX }
                onYChanged: {
                    const maxY = Math.max(0, renderWindow.height - 40)
                    if (y < -12) y = -12
                    else if (y > maxY) y = maxY
                }
            }

            ShellResizeHandles {
                objectName: "waylibMaterialResizeHandles"
                parent: materialWindow
                targetWindow: materialWindow
                windowKey: "material"
                minimumWidth: 520
                minimumHeight: 400
                enabled: materialWindow.visible && !root.materialWindowMaximized && materialWindow.snapState === 0
            }
        }

        // Composição de backdrop para Overlays (wallpaper + clientes + janelas internas, fora de shellChromeLayer)
        Item {
            id: overlayBackdropComposition
            anchors.fill: parent
            visible: false
            readonly property bool hasInternalWindows: filesWindow.visible || materialWindow.visible

            ShaderEffect {
                anchors.fill: parent
                property var source: desktopBackdropSource
                fragmentShader: "qrc:/shaders/v2/valo_backdrop_copy.frag.qsb"
            }

            ShaderEffectSource {
                anchors.fill: parent
                sourceItem: overlayBackdropComposition.hasInternalWindows ? internalWindowsLayer : null
                textureSize: Qt.size(
                    Math.max(1, Math.round(overlayBackdropComposition.width * renderWindow.devicePixelRatio)),
                    Math.max(1, Math.round(overlayBackdropComposition.height * renderWindow.devicePixelRatio)))
                live: overlayBackdropComposition.hasInternalWindows
                recursive: false
                hideSource: false
            }
        }

        ShaderEffectSource {
            id: overlayCompositeBackdropSource
            objectName: "waylibOverlayCompositeBackdropSource"
            anchors.fill: parent
            sourceItem: overlayBackdropComposition.hasInternalWindows ? overlayBackdropComposition : desktopContentLayer
            textureSize: Qt.size(
                Math.max(1, Math.round(renderWindow.width * renderWindow.devicePixelRatio)),
                Math.max(1, Math.round(renderWindow.height * renderWindow.devicePixelRatio)))
            live: true
            hideSource: false
            visible: true
            opacity: 0.0
            z: -100
            recursive: false
            format: ShaderEffectSource.RGBA8
        }

        // 3. Camada de chrome/vidro VALO V2 (sempre acima das janelas internas e clientes)
        Item {
            id: shellChromeLayer
            objectName: "shellChromeLayer"
            anchors.fill: parent
            z: 90

            SystaliaTopBarV2 {
                id: valoTopBar
                objectName: "topBar"
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: 8
                height: 45
                z: 100
                blurProfile: materialWindow.materialActive ? materialWindow.blurProfile : 0
                backdropSource: overlayCompositeBackdropSource
                screenResolution: Qt.vector2d(renderWindow.width * renderWindow.devicePixelRatio,
                                              renderWindow.height * renderWindow.devicePixelRatio)
                animationTime: 0.0
                telemetry: SystemTelemetry
                workspaceManager: WorkspaceManager
                activeWindowTitle: ""
                activeWindowAppId: root.compositorAdapter.surfaceAdapter.activeAppId
                onLauncherRequested: {
                    controlCenter.close()
                    flowMenu.toggle()
                }
                onControlCenterRequested: {
                    flowMenu.close()
                    controlCenter.toggle()
                }
                onTerminalRequested: root.launchDesktopApp(["alacritty", "foot", "konsole", "xterm"], "terminal")
                onPowerRequested: {
                    flowMenu.close()
                    controlCenter.open()
                }
                onWorkspaceSelected: (index) => {
                    controlCenter.close()
                    flowMenu.close()
                    const nextSurf = root.compositorAdapter.surfaceAdapter.topVisibleSurfaceForWorkspace(index)
                    root.compositorAdapter.surfaceAdapter.activateSurface(nextSurf)
                    Qt.callLater(root.rebuildOrderedClientFrames)
                }

                // Impede vazamento de cliques para janelas abaixo da TopBar
                MouseArea {
                    anchors.fill: parent
                    z: -1
                    acceptedButtons: Qt.AllButtons
                    onPressed: (mouse) => { mouse.accepted = true }
                }
            }

            SystaliaDockV2 {
                id: valoDock
                objectName: "valoDockV2"
                anchors.bottom: parent.bottom
                anchors.bottomMargin: root.hasMaximizedWindowInActiveWorkspace ? -height : 12
                anchors.horizontalCenter: parent.horizontalCenter
                z: 95
                visible: opacity > 0.01
                enabled: !root.hasMaximizedWindowInActiveWorkspace
                opacity: root.hasMaximizedWindowInActiveWorkspace ? 0.0 : 1.0
                Behavior on opacity {
                    enabled: !materialWindow.opticalSurface.prefersReducedMotion
                    NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
                }
                Behavior on anchors.bottomMargin {
                    enabled: !materialWindow.opticalSurface.prefersReducedMotion
                    NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
                }
                performanceProfile: !materialWindow.materialActive || materialWindow.blurProfile === 0
                                    ? "performance" : materialWindow.blurProfile === 1 ? "balanced" : "quality"
                backdropSource: overlayCompositeBackdropSource
                screenResolution: Qt.vector2d(renderWindow.width * renderWindow.devicePixelRatio,
                                              renderWindow.height * renderWindow.devicePixelRatio)
                animationTime: 0.0
                filesVisible: filesWindow.visible
                settingsOpen: materialWindow.visible
                refractiveIndex: materialWindow.refractiveIndex
                dispersion: materialWindow.effectiveDispersion
                caustics: materialWindow.caustics
                materialActive: materialWindow.materialActive
                activeAppIds: root.compositorAdapter.surfaceAdapter.activeAppIds

                onFilesRequested: {
                    if (filesWindow.visible)
                        root.minimizeFileWindow()
                    else
                        root.raiseFileWindow()
                }
                onAudioRequested: root.launchDesktopApp(["pavucontrol", "pwvucontrol"], "áudio")
                onTerminalRequested: root.launchDesktopApp(["alacritty", "foot", "konsole", "xterm"], "terminal")
                onIdeRequested: root.launchDesktopApp(["code", "codium"], "IDE")
                onSettingsRequested: {
                    if (materialWindow.visible)
                        root.closeMaterialWindow()
                    else
                        root.raiseMaterialWindow()
                }

                // Impede vazamento de cliques na região da Dock
                MouseArea {
                    anchors.fill: parent
                    z: -1
                    acceptedButtons: Qt.AllButtons
                    onPressed: (mouse) => { mouse.accepted = true }
                }
            }

            SystaliaControlCenterV2 {
                id: controlCenter
                objectName: "waylibControlCenterV2"
                z: 115
                blurProfile: materialWindow.materialActive ? materialWindow.blurProfile : 0
                backdropSource: overlayCompositeBackdropSource
                screenResolution: Qt.vector2d(renderWindow.width * renderWindow.devicePixelRatio,
                                              renderWindow.height * renderWindow.devicePixelRatio)
                animationTime: 0.0
            }

            SystaliaNotificationHost {
                id: notificationHost
                objectName: "waylibNotificationHost"
                z: 118
                blurProfile: materialWindow.materialActive ? materialWindow.blurProfile : 0
                backdropSource: overlayCompositeBackdropSource
                screenResolution: Qt.vector2d(renderWindow.width * renderWindow.devicePixelRatio,
                                              renderWindow.height * renderWindow.devicePixelRatio)
                animationTime: 0.0
            }

            SystaliaFlowMenu {
                id: flowMenu
                objectName: "waylibFlowMenu"
                z: 120
                blurProfile: materialWindow.materialActive ? materialWindow.blurProfile : 0
                backdropSource: overlayCompositeBackdropSource
                screenResolution: Qt.vector2d(renderWindow.width * renderWindow.devicePixelRatio,
                                              renderWindow.height * renderWindow.devicePixelRatio)
                animationTime: 0.0
            }
        }

        Shortcut {
            sequence: "Meta+Space"
            context: Qt.ApplicationShortcut
            onActivated: {
                controlCenter.close()
                flowMenu.toggle()
            }
        }

        Shortcut {
            sequence: "Escape"
            context: Qt.ApplicationShortcut
            enabled: controlCenter.opened
            onActivated: controlCenter.close()
        }

        // 4. Camada de popups XDG (menus, tooltips, comboboxes acima de janelas e chrome)
        Item {
            id: popupLayer
            objectName: "waylibPopupLayer"
            anchors.fill: parent
            z: 120

            function originForParent(parentSurf) {
                if (!parentSurf) {
                    return Qt.point(clientLayer.x, clientLayer.y)
                }
                for (let i = 0; i < surfaceRepeater.count; ++i) {
                    const frameItem = surfaceRepeater.itemAt(i)
                    if (frameItem && frameItem.waylandSurface === parentSurf) {
                        return frameItem.clientOriginIn(popupLayer)
                    }
                }
                return Qt.point(clientLayer.x, clientLayer.y)
            }

            Repeater {
                id: popupRepeater
                model: root.compositorAdapter.surfaceAdapter.popupModel

                delegate: Item {
                    id: popupDelegate
                    required property var surface
                    required property var popupSurface
                    required property var parentSurface
                    required property real popupX
                    required property real popupY

                    readonly property point baseOrigin: popupLayer.originForParent(parentSurface)

                    x: baseOrigin.x + popupX
                    y: baseOrigin.y + popupY
                    width: popupItem.implicitWidth
                    height: popupItem.implicitHeight
                    z: 120

                    XdgPopupSurfaceItem {
                        id: popupItem
                        objectName: "waylibPopupItem"
                        surface: popupDelegate.surface
                        shellSurface: popupDelegate.popupSurface
                    }
                }
            }
        }

        Item {
            id: xwaylandOverlayLayer
            objectName: "waylibXWaylandOverlayLayer"
            anchors.fill: parent
            z: 125

            Repeater {
                model: root.compositorAdapter && root.compositorAdapter.surfaceAdapter
                       ? root.compositorAdapter.surfaceAdapter.xwaylandOverlayModel
                       : null

                delegate: XWaylandSurfaceItem {
                    id: xwaylandOverlayItem
                    objectName: "waylibXWaylandOverlayItem"
                    required property var surface
                    required property var xwaylandSurface
                    required property real overlayX
                    required property real overlayY
                    x: overlayX
                    y: overlayY
                    surface: xwaylandOverlayItem.surface
                    shellSurface: xwaylandOverlayItem.xwaylandSurface
                }
            }
        }

        Shortcut {
            sequence: "Alt+Tab"
            context: Qt.ApplicationShortcut
            onActivated: root.compositorAdapter.surfaceAdapter.cycleFocus()
        }

        Shortcut {
            sequence: "Ctrl+Alt+Left"
            context: Qt.ApplicationShortcut
            onActivated: WorkspaceManager.previousWorkspace()
        }

        Shortcut {
            sequence: "Ctrl+Alt+Right"
            context: Qt.ApplicationShortcut
            onActivated: WorkspaceManager.nextWorkspace()
        }

        // Camada de brilho em software para telas sem controle sysfs por hardware
        Rectangle {
            id: softwareBrightnessDimmer
            objectName: "waylibSoftwareBrightnessDimmer"
            anchors.fill: parent
            z: 9990
            color: "#000000"
            opacity: SystemControl.softwareBrightness
                     ? Math.max(0.0, Math.min(0.85, (100 - SystemControl.brightness) * 0.0085)) : 0
            visible: opacity > 0.01
            enabled: false
        }

        // 5. Camada de cursor acima do wallpaper, janelas, chrome VALO, popups e dimmer
        Item {
            id: cursorOverlayLayer
            objectName: "waylibCursorOverlayLayer"
            anchors.fill: parent
            z: 10000

            GfxV2.ValoSoftwareCursor {
                id: softwarePointerArrow
                objectName: "waylibSoftwarePointer"
                visible: root.compositorAdapter.cursor && root.compositorAdapter.cursor.visible
                cursorState: root.compositorAdapter ? root.compositorAdapter.cursorShapeKey : "default"
                devicePixelRatio: renderWindow.devicePixelRatio
                x: (root.compositorAdapter.cursor ? root.compositorAdapter.cursor.position.x : 0) - hotspotX
                y: (root.compositorAdapter.cursor ? root.compositorAdapter.cursor.position.y : 0) - hotspotY
            }
        }
    }
}
