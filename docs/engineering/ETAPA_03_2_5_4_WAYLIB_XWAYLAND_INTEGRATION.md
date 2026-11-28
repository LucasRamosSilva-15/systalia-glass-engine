# SYSTALIA — ETAPA 03.2.5.4: Integração XWayland Isolado sobre `sge_compositor_waylib`

**Data:** 2026-11-28  
**Branch:** `feat/treeland-waylib-backend`  
**Build único:** `build/waylib` (`Release`, `-Werror`, `-DSGE_ENABLE_WAYLIB_BACKEND=ON`, executável único `./build/waylib/systalia`)  
**Suíte CTest:** 37/37 aprovados (100%)

---

## 1. Resumo das Entregas

1. **Prefixo Waylib/wlroots com XWayland habilitado (`$HOME/.cache/sge-waylib-prefix`):**
   - Dependências XCB (`xcb-util-wm-devel`, `xcb-util-renderutil-devel`, `xcb-util-errors-devel`, `xcb-util-errors`) instaladas no prefixo isolado do usuário e `xwayland.pc` apontando para `/usr/bin/Xwayland` (24.1.14).
   - `Waylib` 0.6.13 + `wlroots` 0.20.2 recompilados com `-DDISABLE_XWAYLAND=OFF -DWLROOTS_XWAYLAND=ON`, resultando em `#define WLR_HAS_XWAYLAND 1` em `include/wlr/config.h` e exportação de `WXWaylandSurface` / `WXWaylandSurfaceItem` em `libwaylibserver.so`.
   - `CMakeLists.txt` atualizado com `add_link_options(-Wl,--disable-new-dtags)` para resolução transitiva de `libxcb-errors.so.0` via `DT_RPATH` sem depender de `LD_LIBRARY_PATH`.

2. **Ciclo de Vida `WXWayland` e Propagação C++ de `DISPLAY`:**
   - [`WaylibCompositorAdapter.hpp`](../../src/compositor/waylib/WaylibCompositorAdapter.hpp) / [`WaylibCompositorAdapter.cpp`](../../src/compositor/waylib/WaylibCompositorAdapter.cpp):
     - Anexo de `WXWayland` em modo lazy/isolado (`m_server->attach<WXWayland>(m_compositor, false)`) quando `/usr/bin/Xwayland` está presente, com degradação graciosa caso ausente.
     - Propriedades `xwaylandEnabled` e `xwaylandDisplayName`, associação ao `WSeat` (`setSeat`), conexão com `WaylibSurfaceAdapter::attachXWayland` e desconexão segura em `shutdown()` antes do reset dos adapters e `m_server->stop()`.
     - Método `bindProcessLauncher(ProcessLauncherService *, bool)` para propagação direta em C++ de `socketName`, `isolatedNestedSession` e `xwaylandDisplayName`, eliminando os `Binding`s QML intermediários.
   - [`ProcessLauncherService.hpp`](../../src/services/applications/ProcessLauncherService.hpp) / [`ProcessLauncherService.cpp`](../../src/services/applications/ProcessLauncherService.cpp) e [`main.cpp`](../../src/app/main.cpp):
     - Propriedade `xwaylandDisplay` e atualização de `waylandProcessEnvironment` para injetar `DISPLAY=<xwaylandDisplay>` quando disponível (ou remover `DISPLAY` em sessão nested isolada quando vazio).

3. **Polimorfismo `WToplevelSurface` e Camada `override_redirect`:**
   - [`WaylibSurfaceAdapter.hpp`](../../src/compositor/waylib/WaylibSurfaceAdapter.hpp) / [`WaylibSurfaceAdapter.cpp`](../../src/compositor/waylib/WaylibSurfaceAdapter.cpp):
     - Refatoração de `WaylibSurfaceListModel` e `WaylibSurfaceAdapter` de `WXdgToplevelSurface *` para `WToplevelSurface *`, atendendo uniformemente `WXdgToplevelSurface` e `WXWaylandSurface` gerenciados, com role `isXWayland` no `windowModel`.
     - Adição de `WaylibXWaylandOverlayModel` (`xwaylandOverlayModel`) para janelas `override_redirect` (`isBypassManager()`), evitando poluição da Dock, `windowModel` e workspace tiling.
   - [`WaylibWindowFrame.qml`](../../src/qml/waylib/WaylibWindowFrame.qml) e [`WaylibNestedShell.qml`](../../src/qml/waylib/WaylibNestedShell.qml):
     - `WaylibWindowFrame` usa `Loader` declarativo com `isXWaylandClient` para instanciar `XWaylandSurfaceItem` ou `XdgToplevelSurfaceItem`.
     - `WaylibNestedShell` passa `isXWaylandClient: clientFrameDelegate.isXWayland`, remove os `Binding`s QML de `ProcessLauncher` e adiciona `waylibXWaylandOverlayLayer` (`z: 125`).

---

## 2. Validação Realizada

- **Build (`Release`, `-Werror`):** `cmake --build build/waylib -j$(nproc)` concluído com `0` erros e `0` warnings.
- **Testes direcionados (`ctest --test-dir build/waylib -R "^(tst_waylib_backend|tst_process_launcher|tst_valo_shell_v2)$" --output-on-failure`):** 3/3 aprovados.
  - Novo slot [`tst_WaylibBackend::xwaylandIsolatedLifecycleAndOverrideRedirect`](../../tests/compositor/tst_WaylibBackend.cpp) valida:
    - `DISPLAY` isolado (`xwaylandDisplayName != DISPLAY` do host) e propagação C++ para `ProcessLauncher`.
    - Cliente real `QT_QPA_PLATFORM=xcb` mapeando `WXWaylandSurface` + `WXWaylandSurfaceItem` com `isXWayland == true`.
    - Janela `override_redirect` (`Qt::ToolTip` 140x90) roteada para `xwaylandOverlayModel` e renderizada em `waylibXWaylandOverlayLayer` sem entrada em `windowModel`.
    - Foco, resize (`520x360`), maximize e fechamento limpo (`RC=0`), além de verificação pós-`shutdown()` com zero processos `Xwayland` órfãos.
- **Suíte completa (`ctest --test-dir build/waylib --output-on-failure`):** **37/37 aprovados (100%)**.
- **Smoke test nested ao vivo (`./build/waylib/systalia --socket sge-nested-poc --auto-quit-ms 4000`):**
  - `XWayland pronto em DISPLAY= ":2"`, cliente Wayland (`RC=0`) e cliente X11 `xcb` (`RC=0`) simultâneos, compositor encerrado com `RC=0` e `Orphan Xwayland under COMP_PID: none`.

---

## 3. Prontidão para DRM/KMS via `WBackend`

Com a base única `Waylib + wlroots + VALO Glass V2` validada (37/37 CTest) e o suporte XWayland isolado integrado sem regressões ou processos órfãos, `sge_compositor_waylib` encontra-se pronto para a etapa seguinte de ativação DRM/KMS via `WBackend`.
