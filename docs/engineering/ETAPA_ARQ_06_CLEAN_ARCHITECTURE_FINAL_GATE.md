# ETAPA ARQ-06 — Higiene Final de Artefatos/Logs Versionados, Atualização dos ADRs (`0001`–`0003`) e Homologação da Base Única `systalia`

**Branch:** `feat/treeland-waylib-backend`  
**Escopo:** `ARQ-16` (Etapa 6 — Fechamento do Blueprint de Arquitetura Limpa)  
**Build oficial:** `build/waylib` (`Release`, `-DSGE_ENABLE_WAYLIB_BACKEND=ON`, `-Werror`)

---

## 1. Resumo Consolidado das 6 Etapas do Blueprint (`ARQ-01` a `ARQ-16`)

1. **Etapa 1 (`ETAPA_ARQ_01_HARDENING_AND_ABI_FIX.md` — `ARQ-01`, `ARQ-02`, `ARQ-10`):** Blindagem de ciclo de vida/`QPointer` no Waylib sem UAF em `shutdown()`, correção do fallback `0.35` em `valo_shadow_v2.frag` para `shadowIntensity <= 0.0`, e alinhamento semântico do slot `124` (`inheritedOpacity`) no UBO `std140`.
2. **Etapa 2 (`ETAPA_ARQ_02_TOKENS_IDLE_SVG_MIGRATION.md` — `ARQ-06`, `ARQ-07`, `ARQ-09`, `ARQ-14`):** Codegen `sge_tokens` a partir de `valo.tokens.json`, remoção de `SystaliaTheme.qml` V1 e opacidades hardcoded, eliminação de `animTimer` 60 Hz ocioso e migração `.png` → `.svg` no QRC.
3. **Etapa 3 (`ETAPA_ARQ_03_GRAPHICS_V2_MODULAR_CACHE_DPR.md` — `ARQ-05`, `ARQ-08`, `ARQ-11`):** Extração modular de `sge_graphics_v2` (zero Wayland, `Qt6::GuiPrivate` `PRIVATE`), compartilhamento de pirâmide Dual-Kawase por `(source, blurProfile)` e suporte a DPR fracionário por output.
4. **Etapa 4 (`ETAPA_ARQ_04_COMPOSITOR_WAYLIB_WM_EXTRACTION.md` — `ARQ-04`, `ARQ-12`, `ARQ-13`):** Extração de `sge_compositor_waylib`, desacoplamento de `InputDeviceManager`, criação de `WaylibWindowController` e migração de z-order/estado de janelas internas/maximização para C++, além da remoção de `findChild<WOutputRenderWindow *>()`.
5. **Etapa 5 (`ETAPA_ARQ_05_SINGLE_EXECUTABLE_LEGACY_REMOVAL.md` — `ARQ-03`, `ARQ-08`, `ARQ-14`, `ARQ-15`):** Consolidação do executável único `systalia`, criação de `sge_shell_valo`, remoção da pilha legada (`sge_core`, `sge_drm_poc`, `QtWaylandCompositor`, `ShellRoot.qml`, `WaylandWindowContainer.qml`, sondas e 24 testes legados) e expansão da cobertura Waylib/E2E em `tst_WaylibBackend.cpp`.
6. **Etapa 6 (esta etapa — `ARQ-16`):** Limpeza de artefatos/logs temporários versionados, reforço do `.gitignore`, atualização dos ADRs `0001`–`0003` e guias operacionais, e homologação final da base única.

---

## 2. Limpeza de Artefatos Versionados e `.gitignore` (`ARQ-16`)

### 2.1. Diretórios e Arquivos Removidos
- `artifacts/graphics-v2-stage-05-4/` e `artifacts/graphics-v2-stage-05-5/` (capturas PNG e `frame-timings.json` históricos).
- `docs/architecture/valo-v1-v2/evidence*` (`evidence/`, `evidence-06-1/` .. `evidence-06-5/`, `evidence-app/`, `evidence-cmake-modular/`, `evidence-release/`).
- `docs/architecture/valo-v1-v2/*.log` e `docs/architecture/valo-v1-v2/*.txt` (logs antigos de build/CTest e inventários temporários).
- `tests/unit/__pycache__/`.

### 2.2. Regras Adicionadas ao `.gitignore`
Atualizado `.gitignore` para bloquear `build/`, `dist/`, `artifacts/`, `systalia-runs/`, `docs/**/tmp-*`, `*.log`, `*.tmp`, `__pycache__/`, `*.pyc` e sockets temporários `sge-nested-poc*`.

---

## 3. Atualização dos ADRs (`0001`–`0003`) e Documentação Operacional

- `docs/architecture/adr/0001-valo-v2-como-renderer-oficial.md`: atualizado para registrar a convergência definitiva no renderer VALO V2 sobre Waylib + wlroots no executável único `systalia` (mantendo `z_systalia_surface_v1` e ABI `std140` 160 bytes).
- `docs/architecture/adr/0002-limites-de-modulos-e-recursos.md`: atualizado com o grafo final de targets CMake (`sge_tokens` → `sge_shaders` → `sge_graphics_v2` → `sge_compositor_waylib` & `sge_shell_valo` → `systalia`).
- `docs/architecture/adr/0003-aposentadoria-decoration-v1.md`: atualizado confirmando a remoção definitiva de `ShellRoot.qml`, `WaylandWindowContainer.qml`, `SystaliaTheme.qml`, sondas acopladas e `useGraphicsV2`.
- `docs/README.md`, `AGENTS.md` e `GEMINI.md`: atualizados para referenciar exclusivamente `./build/waylib/systalia`, o grafo modular consolidado e a suíte de 37 testes CTest (sem menção à bifurcação `OFF`).

---

## 4. Homologação Final (Higiene, Build, CTest e Smoke Test ao Vivo)

- **Auditoria de higiene:** `find artifacts docs/architecture/valo-v1-v2 tests -maxdepth 3 \( -name '__pycache__' -o -name '*.log' -o -name 'evidence*' -o -name 'graphics-v2-stage*' \)` retornou **vazio**.
- **Build incremental (`cmake --build build/waylib -j "$(nproc)"`, `Release`, `-Werror`):** **`0.07 s`** (`real 0.07`, `user 0.05`, `sys 0.02`), 0 warnings/errors.
- **Suíte CTest completa (`ctest --test-dir build/waylib --output-on-failure`):** **`37/37 PASSED`** (`100% tests passed, 0 tests failed out of 37`, **`23.06 sec`**).
- **Smoke test ao vivo nested (`./build/waylib/systalia --socket sge-nested-poc --auto-quit-ms 3500` + 2× `tst_waylib_test_client`):**
  - **`RC1=0`**, **`RC2=0`**, **`RC_COMP=0`**.
  - `[SGE-WAYLIB] Compositor nested/headless iniciado no socket: "sge-nested-poc"`
  - `[SGE-BACKDROP-V2] REAL TEXTURE ATIVA: size=1280x760, rhiTex=0x0, rhi=0x1ec2ddb0`
  - `[SGE-BACKDROP-V2] Blur GPU executado com sucesso! outRhi=0x1f30f6c0, format=1, size=1280x760`
  - `waylib.output.buffer: Selected primary buffer format: "XR24" "(0x34325258)" for output: "WL-1"`

---

## 5. Prontidão para a Etapa 03.2.5.4 (XWayland)

O Blueprint de Arquitetura Limpa (`ARQ-01` a `ARQ-16`) está **100% concluído e homologado**. O repositório encontra-se limpo, modularizado e validado para iniciar imediatamente a **Etapa 03.2.5.4 (Integração XWayland Isolado sobre Waylib)**.
