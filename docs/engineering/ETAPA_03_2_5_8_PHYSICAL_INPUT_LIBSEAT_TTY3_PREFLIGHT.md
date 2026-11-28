# SYSTALIA — Etapa 03.2.5.8: Roteamento de Input Físico (`WInputDevice` → `WSeat`), Atalhos de Emergência de Sessão, Suporte `libseat`/`DRM` no Prefixo e *Preflight* TTY3

**Data:** 2026-11-28  
**Branch:** `feat/treeland-waylib-backend`  
**Build único:** `build/waylib` (`Release`, `-Werror`, `-DSGE_ENABLE_WAYLIB_BACKEND=ON`)

---

## 1. Resumo Executivo

A Etapa `03.2.5.8` conclui toda a preparação de infraestrutura, roteamento de entrada física, atalhos de emergência de sessão e *preflight* automatizado para a futura homologação física controlada no **TTY3** (Etapa `03.2.6`), sem executar qualquer modeset DRM/KMS ou troca de VT durante esta etapa.

### Principais entregas

1. **Prefixo Waylib/wlroots recompilado com `libseat`, `DRM`, `libinput` e `XWayland`:**
   - Dependências rootless extraídas em `$HOME/.cache/sge-waylib-prefix`: `libseat-0.9.3`, `libseat-devel-0.9.3`, `libdisplay-info-0.3.0`, `libdisplay-info-devel-0.3.0` e `hwdata-0.413` (com `hwdata.pc`).
   - `linuxdeepin/treeland` (`baf2a5ecdfc87a052141e9e790920e1b2f817783`) compilado e instalado em `$HOME/.cache/sge-waylib-prefix` com `-DWLROOTS_BACKEND_DRM=ON -DWLROOTS_BACKEND_LIBINPUT=ON -DWLROOTS_SESSION=ON -DDISABLE_XWAYLAND=OFF -DWLROOTS_XWAYLAND=ON -DWLROOTS_BACKEND_X11=OFF -DWLROOTS_RENDERER_VULKAN=OFF`.
   - `wlr/config.h` verificado com:
     - `WLR_HAS_DRM_BACKEND 1`
     - `WLR_HAS_LIBINPUT_BACKEND 1`
     - `WLR_HAS_SESSION 1`
     - `WLR_HAS_XWAYLAND 1`
     - `WLR_HAS_X11_BACKEND 0`
   - Symlink `$HOME/.cache/sge-waylib-prefix/bin/Xwayland -> /usr/bin/Xwayland` criado para garantir resolução do binário `Xwayland` pelo `wlroots`.

2. **Roteamento de dispositivos de entrada (`WBackend` → `WSeat` / `InputDeviceManager`):**
   - `WaylibCompositorAdapter` expõe `Q_PROPERTY(int attachedInputDeviceCount READ attachedInputDeviceCount NOTIFY inputDevicesChanged)`.
   - `onInputAdded` / `onInputRemoved` anexam/desanexam `WInputDevice *` ao `WSeat` (`attachInputDevice`, `setKeyboard` para o primeiro teclado detectado, `detachInputDevice`) e sincronizam com `InputDeviceManager`.

3. **Atalhos de emergência de sessão e troca de VT via `logind`:**
   - `LogindSessionService::switchToVt(int vt)` envia `org.freedesktop.login1.Seat.SwitchTo(uint)` para `/org/freedesktop/login1/seat/auto`.
   - Função pura `WaylibCompositorAdapter::evaluateSessionEmergencyShortcut(Qt::KeyboardModifiers, quint32, int *targetVt, bool *requestQuit)` + `SessionEmergencyEventFilter` (`WSeatEventFilter`) interceptam:
     - `Ctrl+Alt+Backspace` → `QCoreApplication::quit()`
     - `Ctrl+Alt+F1..F12` → `LogindSessionService::switchToVt(vt)`

4. **Criação explícita de backend `BackendMode::DrmKms` sem `qputenv`:**
   - Guardião `evaluateDrmPreconditions(...)` bloqueia execução fora de TTY bare-metal ou com sessão gráfica ativa (`WAYLAND_DISPLAY`/`DISPLAY`).
   - Quando autorizado, cria explicitamente `wlr_session_create`, `wlr_session_open_file`, `wlr_drm_backend_create` e `wlr_libinput_backend_create` anexados via `wlr_multi_backend_add`.

5. **Script de *preflight* & *watchdog* TTY3:**
   - Criado `tools/session/run_tty3_drm_preflight.sh` (executável, **não executado** nesta etapa), com recusa automática em sessão gráfica ativa, `timeout -k 3s 15s` sobre `./build/waylib/systalia --backend drm --auto-quit-ms 8000`, log em `/tmp/systalia-tty3-preflight.log` e `trap restore_vt EXIT INT TERM` restaurando `chvt "$RETURN_VT"` (padrão `2`).

---

## 2. Validação Executada

- **Testes direcionados (`ctest --test-dir build/waylib -R "^tst_waylib_" --output-on-failure`):** `4/4` aprovados (`tst_waylib_compositor_unit`, `tst_waylib_shell_integration`, `tst_waylib_wayland_e2e`, `tst_waylib_xwayland_e2e`).
  - `tst_WaylibCompositorUnit::sessionEmergencyShortcutsEvaluation`: valida `Ctrl+Alt+Backspace`, `Ctrl+Alt+F2`, `Ctrl+Alt+F3` e teclas normais.
  - `tst_WaylibShellIntegration::virtualInputDeviceRoutingToSeat`: cria teclado virtual `wlr_keyboard` (`wlr_keyboard_init`), emite `headlessBackend->events.new_input`, verifica incremento de `attachedInputDeviceCount` e `seat()->keyboard() != nullptr`, e valida remoção limpa após `wlr_keyboard_finish`.
- **Suíte completa (`ctest --test-dir build/waylib --output-on-failure`):** `40/40` aprovados (`100% tests passed`, `25.37 sec`).
- **Smoke test live nested (`./build/waylib/systalia --backend nested --socket sge-nested-poc --auto-quit-ms 4500`):**
  - `XWayland` inicializado (`DISPLAY=":3"`), clientes Wayland + X11 (`xcb`) conectados (`XWayland toplevel added`), saída limpa `RC=0` e zero processos `Xwayland` órfãos no `DISPLAY` do compositor.
- **Execução física DRM/KMS:** estritamente omitida nesta etapa.

---

## 3. Como Executar a Homologação Física Controlada no TTY3 (Etapa 03.2.6)

1. Salve seu trabalho na sessão gráfica atual (KDE Plasma no VT2).
2. Alterne para o TTY3 com `Ctrl+Alt+F3` e faça login no console de texto.
3. No diretório do repositório, execute o *preflight* com *watchdog* automático (retorna automaticamente ao VT2 ao final):
   ```bash
   cd ~/Documentos/systalia-glass-engine
   ./tools/session/run_tty3_drm_preflight.sh
   ```
4. Caso queira retornar manualmente durante a execução, use `Ctrl+Alt+F2` (troca de VT) ou `Ctrl+Alt+Backspace` (encerra o compositor e dispara o *watchdog* para `chvt 2`).
5. Inspecione o log gerado em `/tmp/systalia-tty3-preflight.log`.
