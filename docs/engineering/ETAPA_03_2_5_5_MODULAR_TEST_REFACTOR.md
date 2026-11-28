# SYSTALIA — ETAPA 03.2.5.5: Refatoração Modular de Testes Grandes (`tst_WaylibBackend.cpp` e Auditoria de Coesão em `tests/`)

**Data:** 2026-11-28  
**Branch:** `feat/treeland-waylib-backend`  
**Build único:** `build/waylib` (`Release`, `-Werror`, `-DSGE_ENABLE_WAYLIB_BACKEND=ON`, executável único `./build/waylib/systalia`)  
**Suíte CTest:** **40/40 aprovados (100%)** em **24.66 s**

---

## 1. Inventário de Tamanho Antes e Depois

Na auditoria completa de `tests/` (`8.629` linhas totais antes da refatoração), `tests/compositor/tst_WaylibBackend.cpp` (`1.275` linhas) era o único arquivo monolítico multi-responsabilidade da suíte. Os demais arquivos acima de 400 linhas (`tst_ValoOpticalContractV2.cpp` com `682`, `tst_ValoDockV2.cpp` com `567`, `tst_ValoShellV2.cpp` com `456`, `tst_LogindIntegration.cpp` com `402`) já são coesos e dedicados a um único componente.

| Estado | Arquivo | Linhas | Papel |
|---|---|---:|---|
| **Antes** | `tests/compositor/tst_WaylibBackend.cpp` *(removido)* | 1.275 | Monolito unit + integração QML + E2E Wayland + E2E XWayland |
| **Antes** | `tests/compositor/tst_WaylibTestClient.cpp` | 62 | Cliente de teste Wayland/XCB |
| **Depois** | [`tests/compositor/WaylibTestHarness.hpp`](../../tests/compositor/WaylibTestHarness.hpp) | 315 | Utilitário RAII compartilhado |
| **Depois** | [`tests/compositor/tst_WaylibCompositorUnit.cpp`](../../tests/compositor/tst_WaylibCompositorUnit.cpp) | 176 | Alvo `tst_waylib_compositor_unit` (`unit`) |
| **Depois** | [`tests/compositor/tst_WaylibShellIntegration.cpp`](../../tests/compositor/tst_WaylibShellIntegration.cpp) | 350 | Alvo `tst_waylib_shell_integration` (`integration`) |
| **Depois** | [`tests/compositor/tst_WaylibWaylandE2E.cpp`](../../tests/compositor/tst_WaylibWaylandE2E.cpp) | 371 | Alvo `tst_waylib_wayland_e2e` (`e2e`) |
| **Depois** | [`tests/compositor/tst_WaylibXWaylandE2E.cpp`](../../tests/compositor/tst_WaylibXWaylandE2E.cpp) | 171 | Alvo `tst_waylib_xwayland_e2e` (`e2e`) |
| **Depois** | [`tests/compositor/tst_WaylibTestClient.cpp`](../../tests/compositor/tst_WaylibTestClient.cpp) | 62 | Cliente de teste Wayland/XCB |

---

## 2. Arquitetura do `WaylibTestHarness.hpp`

O utilitário RAII [`WaylibTestHarness.hpp`](../../tests/compositor/WaylibTestHarness.hpp) centraliza o ciclo de vida dos testes Waylib e garante limpeza determinística mesmo em falhas de asserção:

- **Isolamento de `XDG_RUNTIME_DIR`:** `WaylibTestSession` cria um `QTemporaryDir` (`/tmp/sge-waylib-test-XXXXXX`) e restaura o `XDG_RUNTIME_DIR` original no destrutor.
- **Bootstrap tipado sem `findChild`:** `startHeadless()` registra os tipos QML, carrega `WaylibNestedShell.qml`, lê `renderWindow` via `QQmlProperty::read(rootObj, "renderWindow")`, conecta `ProcessLauncher` em C++ (`bindProcessLauncher`) e inicializa `WaylibCompositorAdapter` em modo `Headless`.
- **Gestão e limpeza de subprocessos:** `spawnTestClient()` lança `tst_waylib_test_client` em Wayland ou XCB (`DISPLAY` do `WXWayland`, sem `WAYLAND_DISPLAY`), rastreia os `QProcess` filhos e `cleanupChildren()` / `shutdown()` os encerra com segurança. `hasOrphanXwayland()` verifica via `pgrep -P <pid> Xwayland` a ausência de processos órfãos.
- **Blindagem descoberta durante a refatoração:** `WaylibCompositorAdapter::resolveCursorShapeKey()` passou a verificar `m_seat && m_seat->handle()` antes de chamar `m_seat->pointerFocusSurface()`, evitando segfault quando consultado antes da inicialização do servidor Wayland.

---

## 3. Matriz de Rastreabilidade (100% de Paridade)

| Cenário original em `tst_WaylibBackend.cpp` | Novo alvo modular / slot |
|---|---|
| `initializationFailsGracefullyOnInvalidState` | `tst_waylib_compositor_unit` → `initializationFailsGracefullyOnInvalidState` |
| `windowControllerAndInternalStateCppLogic` (`WaylibWindowController`, `InternalWindowState`, `bindProcessLauncher`) | `tst_waylib_compositor_unit` → `windowController8WayResizeAndBounds`, `internalWindowStateAndProcessLauncherBinding` |
| 11 estados de cursor (`Qt::CursorShape` / `WGlobal::CursorShape`) e precedência | `tst_waylib_compositor_unit` → `cursor11StatesMappingAndPrecedence` (+ hotspots visuais em `tst_waylib_shell_integration`) |
| TopBar, Dock V2, backdrop sem loop, `WSeat`/`WCursor`/`WOutputLayout`, resize `1920x1040`/`1280x760` | `tst_waylib_shell_integration` → `shellChromeLayersAndBackdropSeparation` |
| Control Center, FilesWindow, `ValoInternalWindowBackdropV2`, FlowMenu, `ShellResizeHandles` 8-dir, auto-hide Dock, FPS, pills | `tst_waylib_shell_integration` → `internalWindowsFlowMenuAndResizeHandles` |
| Tokens `ValoTokens`, wallpaper `.svg` sem `.png`/`SystaliaTheme`, ausência de `animTimer` 60Hz, pool `0`, DPR `1.5` | `tst_waylib_shell_integration` → `valoV2TokensSvgAssetsAndIdleTimers` |
| Protocolos Wayland (`wayland-info`) e negociação `WXdgDecorationManager::Server`/`Client` | `tst_waylib_wayland_e2e` → `waylandProtocolsAndXdgDecorationNegotiation` |
| `ProcessLauncher::launch` + cliente único + `WXdgPopupSurface` + `moveRequested`/`resizeRequested` | `tst_waylib_wayland_e2e` → `singleClientPopupAndProcessLauncherE2E` |
| Multi-cliente Alpha/Beta, z-order, transparência acíclica, `toggleMinimize`/`focusOrRestore`, maximize/restore, 8-dir resize, `cycleFocus`, workspaces e `shutdown()` idempotente (`ARQ-01`) | `tst_waylib_wayland_e2e` → `multiClientLifecycleWorkspaceAndIdempotentShutdownE2E` |
| `WXWayland` isolado (`DISPLAY` != host), propagação C++, cliente `xcb`, `isXWayland`, `override_redirect` em `waylibXWaylandOverlayLayer`, resize/maximize/close e zero `Xwayland` órfão | `tst_waylib_xwayland_e2e` → `xwaylandIsolatedLifecycleAndOverrideRedirect` |

---

## 4. Resultados de Execução

- **Alvos modulares (`ctest --test-dir build/waylib -R "^tst_waylib_" --output-on-failure`):**
  - `tst_waylib_compositor_unit` (`unit`): **0.05 s** — PASS
  - `tst_waylib_shell_integration` (`integration`): **1.84 s** — PASS
  - `tst_waylib_wayland_e2e` (`e2e`): **4.60 s** — PASS
  - `tst_waylib_xwayland_e2e` (`e2e`): **1.08 s** — PASS
- **Suíte completa (`ctest --test-dir build/waylib --output-on-failure`):** **40/40 aprovados (100% PASS, 0 falhas)** em **24.66 s** (`unit`: 32, `integration`: 6, `e2e`: 2).
- **Smoke test nested ao vivo (`./build/waylib/systalia --socket sge-nested-poc --auto-quit-ms 4000`):**
  - `XWayland DISPLAY=:2`, cliente Wayland `RC=0`, cliente X11 `xcb` `RC=0`, compositor `RC=0`, `Orphan Xwayland under COMP_PID: none`.

---

## 5. Prontidão para a Etapa 03.2.5.6 / Fase DRM-KMS via `WBackend`

Com a suíte Waylib modularizada em alvos independentes e determinísticos (`40/40` CTest em `build/waylib`) e o ciclo completo Wayland + XWayland validado sem regressões, o projeto está pronto para avançar para a **Etapa 03.2.5.6 / Fase DRM-KMS via `WBackend`**.
