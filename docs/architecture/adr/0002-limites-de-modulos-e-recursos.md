# ADR 0002 — Limites de módulos e recursos

- **Estado:** aceita e concluída no Blueprint de Arquitetura Limpa (`ARQ-03`, `ARQ-04`, `ARQ-08`, `ARQ-09`)
- **Data:** 2026-11-17 (atualizada em 2026-11-28)
- **Contexto:** Anteriormente `sge_core` acoplava compositor legado, serviços, renderers e módulo QML em um único alvo estático. A refatoração modular (`ARQ-01` a `ARQ-16`) separou responsabilidades em alvos unidirecionais com visibilidade estrita.

## Decisão

A arquitetura oficial do SYSTALIA segue o grafo de dependências unidirecional de 5 targets CMake (mais `sge_shaders`) convergindo no executável único **`systalia`**:

```text
sge_tokens ──▶ sge_shaders ──▶ sge_graphics_v2 ──▶ sge_compositor_waylib ──┐
                                      │                                    ├──▶ systalia
                                      └──────────▶ sge_shell_valo ─────────┘
```

- **`sge_tokens` (`cmake/SgeTokens.cmake`):** Single Source of Truth a partir de `src/theme/tokens/valo.tokens.json`, gerando `ValoTokens.hpp` e `ValoTheme.qml`.
- **`sge_shaders` (`cmake/SgeShaders.cmake`):** bytecodes SPIR-V V2 e diagnósticos RHI.
- **`sge_graphics_v2` (`cmake/SgeGraphicsV2.cmake`):** motor óptico RHI (`ValoGlassItemV2`, `ValoShadowItemV2`, `ValoBackdropProviderV2`, `ValoGpuBlurPipelineV2`), zero dependências de Wayland/Waylib/D-Bus e `Qt6::GuiPrivate`/`Vulkan::Vulkan` encapsulados em `PRIVATE`.
- **`sge_compositor_waylib` (`cmake/SgeCompositorWaylib.cmake`):** backend Waylib/wlroots (`WaylibCompositorAdapter`, `WaylibOutputAdapter`, `WaylibSurfaceAdapter`, `WaylibWindowController`) e serviços de sistema desacoplados (`src/services/*`), sem QML visual.
- **`sge_shell_valo` (`cmake/SgeShellValo.cmake`):** módulo QML `Systalia.Engine 1.0` (`STATIC`, `NO_PLUGIN`) empacotando apenas os componentes QML V2 ativos (`WaylibNestedShell.qml`, `WaylibWindowFrame.qml`, `WorkspaceViewport.qml`, `ValoTheme.qml`, controles, painéis, janelas internas, overlays) e vetores `assets/figma/*.svg`.
- **`systalia` (`cmake/SgeInstall.cmake`):** executável principal único (`src/app/main.cpp`) e artefatos de sessão (`systalia-session`, `systalia.desktop`).

## Consequências

- `sge_core`, `sge_drm_poc` e `cmake/SgeQml.cmake` foram eliminados.
- Nenhum componente em `src/shell/` ou `src/controls/` importa `QtWayland.Compositor`.
- Todos os 37 testes da suíte CTest linkam exclusivamente contra os alvos modulares ativos.
