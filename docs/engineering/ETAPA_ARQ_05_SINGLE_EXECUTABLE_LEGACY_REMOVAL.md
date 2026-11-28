# ETAPA ARQ-05 — Consolidação do Executável Único `systalia`, Isolamento de `sge_shell_valo` e Remoção da Pilha Legada

**Branch:** `feat/treeland-waylib-backend`  
**Escopo:** `ARQ-03`, `ARQ-08`, `ARQ-14`, `ARQ-15` (Etapa 5 do Blueprint de Arquitetura Limpa)  
**Build oficial:** `build/waylib` (`Release`, `-DSGE_ENABLE_WAYLIB_BACKEND=ON`, `-Werror`)

---

## 1. Grafo Final de Targets CMake e Remoção do Legado (`ARQ-03`, `ARQ-08`)

```text
sge_tokens ──▶ sge_shaders ──▶ sge_graphics_v2 ──▶ sge_compositor_waylib ──┐
                                      │                                    ├──▶ systalia
                                      └──────────▶ sge_shell_valo ─────────┘
```

- **Targets consolidados:**
  - `sge_tokens` (`cmake/SgeTokens.cmake`): codegen de `ValoTokens.hpp` e `ValoTheme.qml` a partir de `src/theme/tokens/valo.tokens.json`.
  - `sge_shaders` (`cmake/SgeShaders.cmake`): shaders SPIR-V V2 e diagnósticos RHI.
  - `sge_graphics_v2` (`cmake/SgeGraphicsV2.cmake`): motor óptico RHI sem dependências de Wayland/Waylib/D-Bus (`Qt6::GuiPrivate` e `Vulkan::Vulkan` em `PRIVATE`).
  - `sge_compositor_waylib` (`cmake/SgeCompositorWaylib.cmake`): adaptadores Waylib/wlroots e serviços de sistema desacoplados (`InputDeviceManager`, `WorkspaceManagerService`, `LiquidTilingService`, `AppRegistryService`, `ProcessLauncherService`, `NotificationServer`, `SystemControlService`, `SystemTelemetryService`, `LogindSessionService`).
  - `sge_shell_valo` (`cmake/SgeShellValo.cmake`): módulo QML `Systalia.Engine 1.0` (`STATIC`, `NO_PLUGIN`) empacotando apenas os componentes QML V2 ativos (`WaylibNestedShell.qml`, `WaylibWindowFrame.qml`, `WorkspaceViewport.qml`, `ValoTheme.qml`, controles, painéis, janelas internas, overlays e `assets/figma/*.svg`), linkando `WHOLE_ARCHIVE` em `sge_graphics_v2` e `sge_shaders`.
  - `systalia` (`cmake/SgeInstall.cmake`): executável principal único (`src/app/main.cpp` promovido de `src/app/waylib_nested_main.cpp`), linkando `sge_compositor_waylib`, `sge_shell_valo` e `Qt6::QuickControls2`.
- **Confirmação de remoção:**
  - `cmake/SgeCore.cmake` (`sge_core`), `cmake/SgeQml.cmake`, `cmake/SgeDrmPoc.cmake` (`sge_drm_poc`) removidos de `CMakeLists.txt`.
  - `Qt6::WaylandCompositor` removido de `cmake/Dependencies.cmake`.
  - Bifurcação `SGE_ENABLE_WAYLIB_BACKEND=OFF` removida de `CMakeLists.txt` (mantendo erro explícito se `OFF` for passado e aceitando `-DSGE_ENABLE_WAYLIB_BACKEND=ON` no cache sem aviso).
  - `systalia_waylib_nested` removido de `cmake/SgeWaylib.cmake` e `systalia_glass_engine` substituído por `systalia` em `cmake/SgeInstall.cmake` e `data/systalia-session.in`.
  - Auditoria por `rg` confirmou **zero** imports/referências ativas em `src/`, `cmake/` e `data/` para `QtWaylandCompositor`, `QtWayland.Compositor`, `sge_drm_poc`, `sge_core`, `ShellRoot.qml`, `WaylandWindowContainer.qml` ou `useGraphicsV2`.

---

## 2. Arquivos Removidos e Atualizações em Build/Instalação/Ferramentas

### 2.1. Arquivos/Diretórios Removidos
- **Compositor e entry point legados:** `src/app/waylib_nested_main.cpp` (promovido para `src/app/main.cpp` substituindo o antigo `main.cpp`), `src/compositor/{core,outputs,surfaces,windows,xwayland}/`.
- **POC DRM/Vulkan/QPA manual:** `cmake/SgeDrmPoc.cmake`, `src/platform/{drm,qpa}/`, `tools/diagnostics/sge_vulkan_dmabuf_harness.cpp`.
- **Shell legada e sondas de transição:** `src/shell/core/{main,ShellRoot,WaylandClientView,WaylandWindowContainer}.qml`, `src/diagnostics/{ValoHeaderAlignmentProbe,ValoInternalResizeProbe,ValoStabilityProbe}.hpp`.
- **CMake substituído:** `cmake/SgeCore.cmake`, `cmake/SgeQml.cmake`.
- **Testes legados removidos (`tests/`):**
  - `compositor/tst_{SystaliaProtocol,WaylandSocket,XdgDecorations,XdgResize,XdgShell}.cpp`
  - `e2e/tst_WaylandClientLifecycleE2E.cpp`
  - `integration/tst_{ClientSurfaceVisibility,ProtocolRoundtrip,ShellStateRegression,XdgShellDecoration}.cpp`
  - `unit/tst_{DrmBackendPoc,DrmGbmIntegration,IndependentFrameLoop,IndependentVulkanSession,VulkanDmabufAudit,VulkanKmsSync,VulkanQuickRenderer,DeviceLostAndCompositorLifecycle,PageFlipAndUnifiedStartup,UnifiedVulkanGbmPool,ShellRootIntegration,ValoDecorations,OutputManager,XWaylandIntegration}.cpp`
  - `tests/protocol-client/`

### 2.2. Atualizações em `cmake/SgeInstall.cmake`, `cmake/SgeTools.cmake` e Testes Mantidos
- `cmake/SgeInstall.cmake`: cria e instala o alvo único `systalia`, além de `data/systalia-session` (atualizado para executar `systalia`) e `data/systalia.desktop`.
- `src/shell/overlays/SystaliaTaskSwitcher.qml`: removidos `import QtWayland.Compositor` e `WaylandQuickItem`.
- `cmake/SgeTools.cmake`, `tools/artifacts/generate_shell_v2_artifacts.cpp` e `tools/artifacts/generate_stage_05_1_artifacts.cpp`: migrados de `sge_core` / `OutputManagerService` para `sge_graphics_v2` / `sge_shell_valo` / `sge_compositor_waylib` (e `Qt6::GuiPrivate` nos binários que usam `<rhi/qrhi.h>`).
- `tests/CMakeLists.txt`: suíte consolidada com **37 alvos CTest** sem `sge_core`, `sge_drm_poc` ou `Qt6::WaylandCompositor`. Testes unitários adaptados à base limpa:
  - `tst_ValoShellV2.cpp`: removido `OutputManagerService`.
  - `tst_ResourceLeakAudit.cpp`: `windowStackModelLifecycleInLoop()` substituído por `waylibSurfaceAdapterLifecycleInLoop()`.
  - `tst_InputHardwareBackend.cpp`: removido `QtWaylandCompositor` / `OutputManagerService` / `SystaliaCompositor`; usa `attachCompositor` + `setKeyInjector` em objeto desacoplado.
  - `tst_WorkspaceManager.cpp`: removido `SystaliaCompositor`; valida associação por objeto e sinais `activeWindowMoveRequested`.
  - `tst_Phase4Audit.cpp`: substituído `OutputManagerService`/`QWaylandCompositor` por `waylibOutputAdapterInitialStateAndScaleContract()`.
  - `tst_TaskSwitcher.cpp`: valida `WaylibSurfaceAdapter` (modelo vazio, foco e z-order de janelas internas) e carregamento de `SystaliaTaskSwitcher.qml` sem `QtWayland.Compositor`.

---

## 3. Novos Casos de Teste Adicionados em `tests/compositor/tst_WaylibBackend.cpp` (`ARQ-15`)

- `waylandProtocolsAndXdgDecorationNegotiation()`:
  - Verifica `WXdgDecorationManager` (`zxdg_decoration_manager_v1`, modo padrão `WXdgDecorationManager::Server`, alternância `Client` ↔ `Server` com sinal `preferredModeChanged`).
  - Executa `wayland-info` contra o socket isolado comprovando a publicação de `wl_compositor`, `wl_subcompositor`, `xdg_wm_base`, `wp_viewporter`, `wl_data_device_manager`, `xdg_activation_v1` e `zxdg_decoration_manager_v1`.
- `multiClientWorkspaceMoveAndFocusCycleE2E()`:
  - Executa 2 clientes Wayland reais simultâneos (`E2E Alpha` e `E2E Beta` via `tst_waylib_test_client`), valida `resizeSurface(surfA, 640, 440)`, alternância de foco via `cycleFocus()`, movimentação de `surfB` para Workspace 1 via `setSurfaceWorkspace` e comutação `0 -> 1 -> 0` no `WorkspaceManagerService`, fechamento limpo de `surfA` (`exitCode == 0`) e encerramento idempotente (`shutdown()` após dispatch pendente sem UAF).
- Demais slots preservados no mesmo binário: `initializationFailsGracefullyOnInvalidState()`, `windowControllerAndInternalStateCppLogic()` e `headlessAndMultiWindowValoShellLifecycle()`.

---

## 4. Resultados de Build, CTest e Smoke Test ao Vivo

- **Configuração e build (`cmake -S . -B build/waylib -DCMAKE_BUILD_TYPE=Release -DSGE_ENABLE_WAYLIB_BACKEND=ON`, `-Werror`):**
  - 0 warnings, 0 errors; último incremento após ajustes dos testes concluiu em **`11.81 s`** (`user 14.50`, `sys 1.75`).
  - Binário único gerado: `build/waylib/systalia` (`systalia_glass_engine` e `systalia_waylib_nested` ausentes em `build/waylib`).
- **Suíte CTest completa (`ctest --test-dir build/waylib --output-on-failure`):**
  - **`37/37 PASSED`** (`100% tests passed, 0 tests failed out of 37`, **`22.93 sec`** total; labels: 1 `e2e`, 6 `integration`, 31 `unit`).
- **Smoke test ao vivo nested (`./build/waylib/systalia --socket sge-nested-poc --auto-quit-ms 3500` + 2× `tst_waylib_test_client`):**
  - **`RC1=0`**, **`RC2=0`**, **`RC_COMP=0`**.
  - Evidências de execução:
    - `[SGE-WAYLIB] Compositor nested/headless iniciado no socket: "sge-nested-poc"`
    - `[SGE-BACKDROP-V2] REAL TEXTURE ATIVA: size=1280x760, rhiTex=0x0, rhi=0x1a974c30`
    - `[SGE-BACKDROP-V2] Blur GPU executado com sucesso! outRhi=0x1b66d4a0, format=1, size=1280x760`
    - `waylib.output.buffer: Selected primary buffer format: "XR24" "(0x34325258)" for output: "WL-1"`
    - Conexão e remoção limpa dos 2 toplevels XDG (`[SGE-WAYLIB] XDG toplevel added` ×2 → `XDG toplevel removed` ×2).

---

## 5. Prontidão para a Etapa 6 (`ARQ-16`)

A base está consolidada exclusivamente sobre `Waylib + wlroots + VALO Glass V2`, compilando em modo único `systalia` com `-Werror` e 37/37 testes aprovados no CTest, pronta para a **Etapa 6 (Higiene Final de Artefatos/Logs Versionados e Atualização dos ADRs `0001`–`0003` — `ARQ-16`)**.
