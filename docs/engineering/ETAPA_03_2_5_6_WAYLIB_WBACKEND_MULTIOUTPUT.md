# SYSTALIA — ETAPA 03.2.5.6: Arquitetura Multi-Backend via `WBackend` (`NestedWayland`, `Headless` e Preparação `DrmKms` com `LogindSessionService`) e Multi-Output Hotplug

**Data:** 2026-11-28  
**Branch:** `feat/treeland-waylib-backend`  
**Build único:** `build/waylib` (`Release`, `-Werror`, `-DSGE_ENABLE_WAYLIB_BACKEND=ON`, executável único `./build/waylib/systalia`)  
**Suíte CTest:** **40/40 aprovados (100%)** em **24.73 s**  
**Restrição DRM/KMS:** Nenhuma execução DRM física realizada (somente `headless` e `nested`).

---

## 1. Arquitetura de `BackendMode`, `LogindSessionService` e Trava de Segurança DRM

- [`WaylibCompositorAdapter.hpp`](../../src/compositor/waylib/WaylibCompositorAdapter.hpp) / [`WaylibCompositorAdapter.cpp`](../../src/compositor/waylib/WaylibCompositorAdapter.cpp):
  - `enum class BackendMode { Auto, NestedWayland, Headless, DrmKms };` (`Q_ENUM(BackendMode)`).
  - Propriedades reativas `requestedBackendMode` e `activeBackendKind` (`"nested-wayland"`, `"headless"`, `"drm-kms"`).
  - Resolução determinística via `resolveEffectiveBackendMode(...)`:
    - `Headless`: configura explicitamente `WLR_BACKENDS="headless"`.
    - `NestedWayland` (ou `Auto` com `WAYLAND_DISPLAY` / `DISPLAY` presente): exige `WAYLAND_DISPLAY` e configura `WLR_BACKENDS="wayland"`, bloqueando fallback implícito para DRM físico (e evitando backend X11 desabilitado em tempo de compilação no `wlroots` do prefixo).
    - `DrmKms` (ou `Auto` em TTY puro sem `WAYLAND_DISPLAY`/`DISPLAY`): executa primeiro `evaluateDrmPreconditions(...)` antes de instanciar `WBackend` ou tocar `/dev/dri/card*`. Se houver sessão gráfica ativa ou `LogindSessionService` sem `active && hasControl`, `initialize()` aborta com mensagem diagnóstica segura.
- [`src/app/main.cpp`](../../src/app/main.cpp):
  - Suporte a `--backend <auto|nested|headless|drm>` mantendo `--headless` e `--drm` retrocompatíveis.
  - Quando `effectiveMode == BackendMode::DrmKms`, conecta `LogindSessionService` via `attachLogindSessionService(...)`.

---

## 2. Multi-Output Hotplug e Conexão com `InputDeviceManager`

- [`WaylibOutputAdapter.hpp`](../../src/compositor/waylib/WaylibOutputAdapter.hpp) / [`WaylibOutputAdapter.cpp`](../../src/compositor/waylib/WaylibOutputAdapter.cpp):
  - Propriedades `outputCount` (`NOTIFY outputsChanged`), `primaryOutput` (`NOTIFY primaryOutputChanged`) e `Q_INVOKABLE QVariantList outputsSnapshot() const` (`name`, `width`, `height`, `scale`, `x`, `y`, `primary`).
  - Promoção automática de saída primária em `onOutputRemoved()` quando a saída primária atual é desconectada e outra permanece ativa, emitindo `primaryOutputChanged()`, `primaryOutputScaleChanged()`, `outputsChanged()`, `outputCountChanged()` e `outputReady(newPrimary)`.
  - Preservação de dimensões explícitas de saídas secundárias hotplugged em `onViewportInitialized()` (sem sobrescrever com o tamanho da janela primária).
  - Remoção segura de listeners `wl_list` em `removeRequestStateListener()` e `reset()` (`ARQ-01`).
- **Integração `InputDeviceManager`:**
  - `WaylibCompositorAdapter::attachInputDeviceManager(InputDeviceManager *)` conecta `InputDeviceManager` ao compositor via API pública Qt (sem headers privados de `wlroots` em `InputDeviceManager`), sincronizando `kmsDisplayBounds` e mantendo `attachedInputDeviceCount()` atualizado em `onInputAdded`/`onInputRemoved`.

---

## 3. Testes Adicionados e Resultados

- [`tst_WaylibCompositorUnit.cpp`](../../tests/compositor/tst_WaylibCompositorUnit.cpp):
  - Novo slot `backendModeResolutionDrmGuardAndInputManager()` validando `resolveEffectiveBackendMode`, rejeição segura de `DrmKms` em sessão gráfica ativa ou sem controle `logind` (sem tocar `/dev/dri/card*`), aprovação simulada em TTY válido, `outputsSnapshot()` inicial e vínculo com `InputDeviceManager`.
- [`tst_WaylibShellIntegration.cpp`](../../tests/compositor/tst_WaylibShellIntegration.cpp):
  - Novo slot `multiOutputHotplugAndPrimaryPromotion()` validando `activeBackendKind == "headless"`, `outputsSnapshot()`, adição dinâmica de segunda saída virtual `1024x600` via `wlr_headless_add_output` no child backend `headless` de `wlr_multi_backend` (`outputCount` `1 → 2`), desconexão da saída primária (`2 → 1`) com promoção automática da saída `1024x600` para primária e zero vazamento de listeners (`ARQ-01`).

### Execução Verificada
- **Alvos modulares (`ctest --test-dir build/waylib -R "^tst_waylib_" --output-on-failure`):**
  - `tst_waylib_compositor_unit`: **0.04 s** — PASS
  - `tst_waylib_shell_integration`: **1.99 s** — PASS
  - `tst_waylib_wayland_e2e`: **4.61 s** — PASS
  - `tst_waylib_xwayland_e2e`: **1.10 s** — PASS
- **Suíte completa (`ctest --test-dir build/waylib --output-on-failure`):** **40/40 aprovados (100% PASS, 0 falhas)** em **24.73 s**.
- **Smoke test nested ao vivo (`./build/waylib/systalia --backend nested --socket sge-nested-poc --auto-quit-ms 3500`):**
  - `XWayland DISPLAY=:2`, cliente Wayland `RC=0`, cliente X11 `xcb` `RC=0`, compositor `RC=0`, `Orphan Xwayland under COMP_PID: none`.
