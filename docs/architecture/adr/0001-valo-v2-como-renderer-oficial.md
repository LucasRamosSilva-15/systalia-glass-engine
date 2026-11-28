# ADR 0001 — VALO V2 como renderer oficial

- **Estado:** aceita e concluída na Consolidação 06.6B e homologada na Arquitetura Limpa (`ARQ-01` a `ARQ-16`)
- **Data:** 2026-11-17 (atualizada em 2026-11-28)
- **Contexto:** Na transição inicial, a shell principal já usava VALO V2, mas o renderer V1 e o compositor legado `QtWaylandCompositor` (`sge_core` / `sge_drm_poc`) ainda coexistiam em fallback e testes.

## Decisão

Convergir definitivamente para o motor óptico **VALO Glass V2** sobre o backend único **Waylib + wlroots**, no executável único **`systalia`**. O renderer V1, `SystaliaTheme.qml`, `ShellRoot.qml`, `WaylandWindowContainer.qml`, `sge_core` e `sge_drm_poc` foram removidos da base ativa.

O protocolo Wayland versionado `z_systalia_surface_v1` e os contratos ABI `std140` (160 bytes em `SystaliaSurfacePropsV2.hpp`, incluindo `inheritedOpacity` no offset 124 e `ValoStd140Matrix.hpp`) são preservados como contratos oficiais do motor gráfico V2.

## Consequências

- **Renderer único:** `sge_graphics_v2` + `sge_shaders` constituem a única implementação óptica ativa, com pirâmide Dual-Kawase GPU compartilhada via `ValoBackdropProviderV2`, tokens gerados a partir de `src/theme/tokens/valo.tokens.json` (`sge_tokens`) e suporte a multi-output/DPR fracionário.
- **Compositor único:** `sge_compositor_waylib` (Waylib/wlroots) substituiu integralmente `QtWaylandCompositor` e `sge_drm_poc`; a integração XWayland nativa (`WXWayland`) será construída diretamente sobre essa base limpa na Etapa 03.2.5.4.
