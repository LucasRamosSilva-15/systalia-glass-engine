# Documentação Técnica — SYSTALIA Glass Engine

Índice de navegação da arquitetura, decisões de design (ADRs), manutenção e relatórios do motor gráfico **VALO Graphics 2.0** sobre **Waylib + wlroots**.

## Arquitetura e Decisões (ADRs)
- [ADR 0001 — VALO V2 como renderer oficial](architecture/adr/0001-valo-v2-como-renderer-oficial.md)
- [ADR 0002 — Limites de módulos e recursos](architecture/adr/0002-limites-de-modulos-e-recursos.md)
- [ADR 0003 — Aposentadoria de `decorationV1` e da pilha legada](architecture/adr/0003-aposentadoria-decoration-v1.md)

## Arquitetura Modular Consolidada
Grafo oficial de 5 targets CMake (mais `sge_shaders`) convergindo no executável único **`systalia`**:
- `sge_tokens` → `sge_shaders` → `sge_graphics_v2` → `sge_compositor_waylib` & `sge_shell_valo` → `systalia`

## Relatórios de Engenharia (Blueprint de Arquitetura Limpa)
- [ETAPA ARQ-01 — Blindagem de Segurança e ABI](engineering/ETAPA_ARQ_01_HARDENING_AND_ABI_FIX.md)
- [ETAPA ARQ-02 — Tokens, Idle e Migração SVG](engineering/ETAPA_ARQ_02_TOKENS_IDLE_SVG_MIGRATION.md)
- [ETAPA ARQ-03 — `sge_graphics_v2` Modular, Cache Dual-Kawase e DPR](engineering/ETAPA_ARQ_03_GRAPHICS_V2_MODULAR_CACHE_DPR.md)
- [ETAPA ARQ-04 — `sge_compositor_waylib` e WM em C++](engineering/ETAPA_ARQ_04_COMPOSITOR_WAYLIB_WM_EXTRACTION.md)
- [ETAPA ARQ-05 — Executável Único `systalia` e Remoção do Legado](engineering/ETAPA_ARQ_05_SINGLE_EXECUTABLE_LEGACY_REMOVAL.md)
- [ETAPA ARQ-06 — Higiene Final e Homologação da Base Limpa](engineering/ETAPA_ARQ_06_CLEAN_ARCHITECTURE_FINAL_GATE.md)

## Manutenção e Governança de Evidências
- [Política Oficial de Retenção de Evidências](architecture/maintenance/SYSTALIA_DEBUG_RETENTION_POLICY.md)
- [Relatório de Limpeza 06.6A](architecture/maintenance/DEBUG_CLEANUP_REPORT.md)
- [Endurecimento do Ciclo de Vida 06.6A.2](architecture/maintenance/DEBUG_CLEANUP_HARDENING_06_6A_2.md)

## Motor Gráfico VALO Graphics 2.0
- [Arquitetura VALO Graphics 2.0](graphics-v2/ARCHITECTURE.md)

## Fluxo padrão de build, testes e execução nested
Toda compilação, execução da suíte consolidada (37 testes CTest) e validação nested utiliza o diretório incremental único `Release` `build/waylib` com `-Werror`:

```bash
cmake -S . -B build/waylib -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DSGE_ENABLE_WAYLIB_BACKEND=ON \
  -DCMAKE_PREFIX_PATH="$HOME/.cache/sge-waylib-prefix"

cmake --build build/waylib -j "$(nproc)"
ctest --test-dir build/waylib --output-on-failure
./build/waylib/systalia --socket sge-nested-poc --auto-quit-ms 3500
```

O Waylib é o único backend oficial (`SGE_ENABLE_WAYLIB_BACKEND=OFF` foi removido).
