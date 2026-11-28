# ETAPA ARQ-04 — Extração Modular de `sge_compositor_waylib` e Migração da Lógica de Window Management do QML para C++

**Branch:** `feat/treeland-waylib-backend`  
**Escopo:** `ARQ-04`, `ARQ-12`, `ARQ-13` (Etapa 4 do Blueprint de Arquitetura Limpa)  
**Build oficial:** `build/waylib` (`Release`, `-DSGE_ENABLE_WAYLIB_BACKEND=ON`, `-Werror`)

---

## 1. Resumo das Alterações

1. **Extração Modular de `sge_compositor_waylib` (`cmake/SgeCompositorWaylib.cmake`, `CMakeLists.txt`, `cmake/SgeWaylib.cmake`, `cmake/SgeCore.cmake`, `tests/CMakeLists.txt`):**
   - Criado o módulo `sge_compositor_waylib` reunindo `src/compositor/waylib/*` e `src/services/*`, com dependências `PUBLIC` em `sge_graphics_v2`, `Sge::WaylibServer`, `Qt6::Quick`, `Qt6::DBus` e `PkgConfig::WAYLAND_SERVER`.
   - Removida a chamada `qml_register_types_Systalia_Engine()` de `WaylibCompositorAdapter.cpp` e movida para `src/app/waylib_nested_main.cpp` e `tests/compositor/tst_WaylibBackend.cpp`, eliminando dependência circular de linkagem com `sge_core`.
   - `InputDeviceManager` (`src/services/input/InputDeviceManager.{hpp,cpp}`) desacoplado de `QtWaylandCompositor` e `OutputManagerService.hpp`: `attachCompositor(QObject *)`, `targetSeat() -> QObject *` e callbacks explícitos (`setKeyInjector`, `setSceneWindowProvider`, `setCursorPositionObserver`) conectados em `src/compositor/core/SystaliaCompositor.cpp`.

2. **Migração de Window Management de QML para C++ (`WaylibWindowController`, `WaylibSurfaceAdapter`):**
   - Criado `src/compositor/waylib/WaylibWindowController.{hpp,cpp}` (`QML_ELEMENT`, não-`final`) para centralizar resize em 8 direções (`beginResize`, `updateResize`, `finishResize`), cálculo de limites de maximização (`maximizedBounds`, `maximizedClientSize`, `computeMaximizedBounds` retornando `[8, 60, w - 16, h - 68]`), clamping de janelas flutuantes (`clampFloatingPosition`) e seleção de cursor por borda (`cursorKeyForEdges`). Registrado em `WaylibCompositorAdapter::registerQmlTypes()`.
   - Atualizado `src/compositor/waylib/WaylibSurfaceAdapter.{hpp,cpp}`:
     - Removido `maximizedRevision` (`ARQ-13`).
     - Adicionados `hasMaximizedWindowInActiveWorkspace`, `orderedClientSurfaces` (z-order unificado) e `InternalWindowState` para janelas internas (`files` e `material`: `initializeInternalWindows`, `raiseInternalWindow`, `minimizeInternalWindow`, `closeInternalWindow`, `toggleInternalWindowMaximized`, `setInternalWindowGeometry`, `setInternalWindowWorkspace`, `updateDesktopSizeForInternalWindows`).
     - Conectado `WorkspaceManagerService::currentWorkspaceChanged` a `maximizedStateChanged`.
     - Restrito o incremento de `m_flushGeneration` exclusivamente a `reset()` para não invalidar `scheduleDisplayFlush()`.
   - Refatorados `src/qml/waylib/WaylibWindowFrame.qml` e `src/qml/waylib/WaylibNestedShell.qml` para delegar resize em 8 direções, clamping, bounds de maximização, ordenação de clientes e estado das janelas internas ao C++ (`WaylibWindowController` e `WaylibSurfaceAdapter`), sincronizados via `Connections { onInternalWindowsChanged() }`.

3. **Acesso Direto a `WOutputRenderWindow` sem `findChild` (`ARQ-12`):**
   - Exposta `readonly property alias renderWindow: renderWindow` em `WaylibNestedShell.qml`.
   - Substituído `rootObj->findChild<WOutputRenderWindow *>()` por `QQmlProperty::read(rootObj, QStringLiteral("renderWindow"))` em `src/app/waylib_nested_main.cpp` e `tests/compositor/tst_WaylibBackend.cpp`.

---

## 2. Cobertura de Testes Adicionada

- `tests/compositor/tst_WaylibBackend.cpp`: adicionado o caso `windowControllerAndInternalStateCppLogic()` cobrindo:
  - Resize em 8 direções (`LeftEdge | TopEdge`, preservação de `fixedRight`/`fixedBottom` e respeito a `minimumSize`);
  - `clampFloatingPosition`;
  - `maximizedBounds(1280, 760) == QRectF(8, 60, 1264, 692)`;
  - Estado C++ de janelas internas no `WaylibSurfaceAdapter` e atualização de `hasMaximizedWindowInActiveWorkspace`.
- `tests/unit/tst_InputHardwareBackend.cpp`: adaptado à assinatura desacoplada de `InputDeviceManager`.

---

## 3. Resultados de Build, Testes e Smoke Test (após a última edição)

- **Build incremental C++ (`cmake --build build/waylib -j "$(nproc)"`):** `real 16.08` s (`-Werror`, 0 avisos/erros).
- **Build incremental QML final (`cmake --build build/waylib -j "$(nproc)"`):** `real 0.73` s (`-Werror`, 0 avisos/erros).
- **Testes direcionados (`tst_workspace_manager`, `tst_liquid_tiling`, `tst_input_hardware_backend`, `tst_valo_shell_v2`, `tst_waylib_backend`):** `5/5 PASSED` (`7.00 sec` total: `0.76 s`, `0.05 s`, `0.05 s`, `0.52 s`, `5.62 s`).
- **Suíte completa (`ctest --test-dir build/waylib --output-on-failure`):** **`61/61 PASSED`** (`100% tests passed, 0 tests failed out of 61`, `43.64 sec`).
- **Smoke test nested live (`./build/waylib/systalia_waylib_nested --socket sge-nested-poc --auto-quit-ms 3500`):** **`SMOKE_RC=0`**, com logs confirmando inicialização do compositor no socket `"sge-nested-poc"`, textura real de backdrop (`1280x760`), execução de blur GPU (`format=1, size=1280x760`) e buffer primário `"XR24"` no output `"WL-1"`.
