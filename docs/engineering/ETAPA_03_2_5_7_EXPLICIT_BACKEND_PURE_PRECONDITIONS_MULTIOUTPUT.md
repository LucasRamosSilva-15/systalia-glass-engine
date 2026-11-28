# SYSTALIA — ETAPA 03.2.5.7: Criação Explícita de Backends C++ (`wlroots`/`Waylib`), Pré-Checagem DRM Pura via `DrmSessionSnapshot` e Renderização Multi-Output na Shell

**Data:** 2026-11-28  
**Branch:** `feat/treeland-waylib-backend`  
**Build único:** `build/waylib` (`Release`, `-Werror`, `-DSGE_ENABLE_WAYLIB_BACKEND=ON`, executável único `./build/waylib/systalia`)  
**Suíte CTest:** **40/40 aprovados (100%)** em **24.90 s**  
**Restrição DRM/KMS:** Nenhuma execução DRM física realizada (somente `headless` e `nested`).

---

## 1. Funções Puras de Decisão e Pré-Checagem DRM (`EnvironmentSnapshot` / `DrmSessionSnapshot`)

- [`WaylibCompositorAdapter.hpp`](../../src/compositor/waylib/WaylibCompositorAdapter.hpp) / [`WaylibCompositorAdapter.cpp`](../../src/compositor/waylib/WaylibCompositorAdapter.cpp):
  - Structs `EnvironmentSnapshot` (`hasWaylandDisplay`, `hasX11Display`, `sessionType`) e `DrmSessionSnapshot` (`env`, `logindAvailable`, `logindSessionActive`, `logindHasSessionControl`, `virtualTerminal`, `hasDrmDevice`).
  - `resolveEffectiveBackendMode(BackendMode, const EnvironmentSnapshot &)` e `evaluateDrmPreconditions(const DrmSessionSnapshot &, QString *reasonOut)` implementadas como funções puras determinísticas sem leitura de ambiente interno nem `qputenv`.
  - Captura de runtime isolada em `captureCurrentEnvironmentSnapshot()` e `captureDrmSessionSnapshot(const LogindSessionService *)`, chamada apenas em `initialize()` e [`main.cpp`](../../src/app/main.cpp).

---

## 2. Criação Explícita de Backends C++ (`wlr_multi_backend`)

- Na auditoria de `waylibserver/wbackend.h`, confirmou-se que `WBackend` em Waylib 0.6.13 possui apenas `explicit WBackend()`, invocando `wlr_backend_autocreate` em `WBackend::create(WServer *)`.
- Em `WaylibCompositorAdapter::initialize()`:
  - Um guard RAII local (`ScopedWlrBackends`) protege apenas a chamada `m_server->start()` contra fallback DRM em TTY ou falha quando `XDG_RUNTIME_DIR` está isolado nos testes, restaurando imediatamente o ambiente ao sair do escopo.
  - Em seguida, antes de `wlr_backend_start()`, os child backends de `m_backend->handle()` (`wlr_multi_backend *`) são substituídos explicitamente via `wlr_multi_backend_remove` + `wlr_backend_destroy` e recriados via API C++ explícita:
    - `BackendMode::Headless`: `wlr_headless_backend_create(eventLoop)` + `wlr_multi_backend_add(...)` e `wlr_headless_add_output(child, 1280, 760)`.
    - `BackendMode::NestedWayland`: `wlr_wl_backend_create(eventLoop, nullptr)` + `wlr_multi_backend_add(...)` e `wlr_wl_output_create(child)`.
    - `BackendMode::DrmKms`: protegido antecipadamente por `evaluateDrmPreconditions`; o `wlroots` deste prefixo foi compilado com `-Dsession=disabled`, portanto o controle de sessão bare-metal permanece delegado ao `LogindSessionService`.

---

## 3. `WaylibOutputListModel` (`outputModel`) e Renderização Multi-Output na Shell

- [`WaylibOutputAdapter.hpp`](../../src/compositor/waylib/WaylibOutputAdapter.hpp) / [`WaylibOutputAdapter.cpp`](../../src/compositor/waylib/WaylibOutputAdapter.cpp):
  - Novo `WaylibOutputListModel` exposto em `Q_PROPERTY(QAbstractItemModel *outputModel READ outputModel CONSTANT)` com roles `output`, `name`, `outputWidth`, `outputHeight`, `outputScale`, `outputX`, `outputY` e `isPrimary` (prefixados para não colidir com propriedades `FINAL` de `QQuickItem`).
  - `syncOutputLayoutAndModel()` posiciona saídas secundárias lado a lado (`nextX += logicalW`) via `wlr_output_layout_add` e atualiza `outputModel` em adição, resize e remoção/promoção.
- [`WaylibNestedShell.qml`](../../src/qml/waylib/WaylibNestedShell.qml):
  - `Repeater` declarativo (`secondaryOutputsRepeater`) sobre `compositorAdapter.outputAdapter.outputModel` instanciando superfícies `waylibSecondaryOutputSurface` para saídas secundárias (`!isPrimary`), complementando o `DynamicCreatorComponent` (`OutputItem` + `OutputViewport`).

---

## 4. Resultados de Validação

- [`tst_WaylibCompositorUnit.cpp`](../../tests/compositor/tst_WaylibCompositorUnit.cpp): `backendModeResolutionDrmGuardAndInputManager()` validado com `EnvironmentSnapshot` / `DrmSessionSnapshot` puros (zero `qputenv`) e `outputModel`.
- [`tst_WaylibShellIntegration.cpp`](../../tests/compositor/tst_WaylibShellIntegration.cpp): `multiOutputHotplugAndPrimaryPromotion()` validando `outputModel->rowCount()` (`1 → 2 → 1`), criação de `waylibSecondaryOutputSurface` / `waylibOutputViewport` secundários (`x > 0`), promoção da saída primária e shutdown limpo sem vazamento de listeners (`ARQ-01`).
- **Alvos modulares (`ctest --test-dir build/waylib -R "^tst_waylib_" --output-on-failure`):** 4/4 aprovados (`tst_waylib_compositor_unit` 0.04 s, `tst_waylib_shell_integration` 1.95 s, `tst_waylib_wayland_e2e` 4.71 s, `tst_waylib_xwayland_e2e` 1.06 s).
- **Suíte completa (`ctest --test-dir build/waylib --output-on-failure`):** **40/40 aprovados (100% PASS, 0 falhas)** em **24.90 s**.
- **Smoke test nested ao vivo (`./build/waylib/systalia --backend nested --socket sge-nested-poc --auto-quit-ms 3500`):** `XWayland DISPLAY=:2`, cliente Wayland `RC=0`, cliente X11 `xcb` `RC=0`, compositor `RC=0`, `Orphan Xwayland under COMP_PID: none`.
