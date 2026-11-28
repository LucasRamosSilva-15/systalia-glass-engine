# ADR 0003 — Aposentadoria de `decorationV1`, `WaylandWindowContainer` e `useGraphicsV2`

- **Estado:** aceita na Consolidação 06.5 e concluída definitivamente na Arquitetura Limpa (`ARQ-03`, `ARQ-14`, `ARQ-15`)
- **Data:** 2026-11-21 (atualizada em 2026-11-28)
- **Contexto:** Na Consolidação 06.5, `decorationV1` foi aposentada em `WaylandWindowContainer.qml`, mantendo temporariamente `useGraphicsV2` e arquivos legados até a migração completa dos consumidores.

## Decisão

1. **Remoção física definitiva da shell e decorações legadas:** `ShellRoot.qml`, `WaylandWindowContainer.qml`, `WaylandClientView.qml`, `main.qml`, `SystaliaTheme.qml` (V1) e as sondas diagnósticas acopladas (`ValoHeaderAlignmentProbe.hpp`, `ValoInternalResizeProbe.hpp`, `ValoStabilityProbe.hpp`) foram removidos do repositório.
2. **Eliminação completa de `useGraphicsV2`:** Não existe mais propriedade ou flag de seleção V1/V2; a decoração server-side única é `WaylibWindowFrame.qml` sobre `ValoMaterialSurfaceV2` e `WaylibWindowController`.
3. **Alinhamento da suíte de testes:** Os testes exclusivos de `SystaliaCompositor`/`ShellRoot.qml`/`sge_drm_poc` foram removidos e substituídos por cobertura direta no backend Waylib (`tst_waylib_backend`) dentro da suíte consolidada de 37 testes.

## Consequências

- Não há mais código V1, fallbacks de decoração ou `QtWayland.Compositor` na árvore ativa.
- A evolução de decorações e janelas (incluindo futuro suporte XWayland na Etapa 03.2.5.4) ocorre exclusivamente em `WaylibWindowFrame.qml`, `WaylibSurfaceAdapter` e `WaylibWindowController`.
