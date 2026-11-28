# SYSTALIA — ETAPA ARQ-03 (Etapa 3 do Blueprint de Arquitetura Limpa)
## Extração Modular de `sge_graphics_v2`, Compartilhamento de Pirâmide Dual-Kawase (`ARQ-05`) e Suporte Multi-Output / DPR Fracionário (`ARQ-11`)

**Repositório:** `LucasRamosSilva-15/systalia-glass-engine`  
**Branch:** `feat/treeland-waylib-backend`  
**Data:** 2026-11-28  
**Status:** Concluída (`61/61` CTest com `-DSGE_ENABLE_WAYLIB_BACKEND=ON`, build incremental `13.21 s`, smoke test nested ao vivo `RC=0`)

---

## 1. Extração Modular de `sge_graphics_v2` (`ARQ-08`)

- Criado [`cmake/SgeGraphicsV2.cmake`](../../cmake/SgeGraphicsV2.cmake) e incluído em [`CMakeLists.txt`](../../CMakeLists.txt) antes de `SgeCore.cmake`.
- O target estático `sge_graphics_v2` agrupa exclusivamente:
  - `src/graphics/shared/*` (`ValoStd140Matrix.hpp`, `SystaliaClientClip.hpp`)
  - `src/graphics/v2/{core,geometry,blur,backdrop,materials,shadows}/*`
  - [`src/graphics/v2/core/ValoGraphicsV2Registration.cpp`](../../src/graphics/v2/core/ValoGraphicsV2Registration.cpp) (`Q_COREAPP_STARTUP_FUNCTION` registrando `ValoOpticalContext`, `ValoBackdropProviderV2`, `ValoGlassItemV2` e `ValoShadowItemV2` em `Systalia.Engine 1.0`).
- **Isolamento de dependências:**
  - `PUBLIC`: `Qt6::Core`, `Qt6::Gui`, `Qt6::Quick`, `sge_shaders`.
  - `PRIVATE`: `Qt6::GuiPrivate`, `Vulkan::Vulkan`.
  - **Zero** dependências de `Wayland`, `wlroots`, `Waylib` ou `Qt6::DBus`.
- [`cmake/SgeCore.cmake`](../../cmake/SgeCore.cmake) foi atualizado para consumir `sge_graphics_v2` (`$<LINK_LIBRARY:WHOLE_ARCHIVE,sge_graphics_v2>`), preservando retrocompatibilidade total com todos os alvos até a Etapa 5.

---

## 2. Cache Compartilhado Dual-Kawase e `clientBackdropPool` Sob Demanda (`ARQ-05`)

- **`ValoBackdropProviderV2.{hpp,cpp}`:**
  - Implementado registro compartilhado thread-safe (`SharedBlurKey` = `(QRhi*, QQuickItem* source, int profile, QSize sourceSize)` + `std::weak_ptr<SharedBlurEntry>`).
  - No `onBeforeRendering()`, o primeiro consumidor executa `ValoGpuBlurPipelineV2::prepare()` + `execute()` e marca `executedInCurrentFrame = true` (resetado no `QQuickWindow::afterRendering`). Os demais consumidores no mesmo frame reutilizam diretamente `outputTexture` sem passes GPU redundantes (`sharedCacheHits()`).
  - Em `releaseResources()`, `std::shared_ptr<SharedBlurEntry>` é liberado na render thread via `scheduleRenderJob(AfterRenderingStage)`.
- **`WaylibNestedShell.qml`:**
  - Substituído `model: root.maxClientStages` por `readonly property int neededClientBackdropStages: Math.min(Math.max(0, orderedClientFrames.length - 1), maxClientStages)`.
  - Com 0 ou 1 janela cliente aberta, `neededClientBackdropStages == 0` (zero estágios alocados); com 2 clientes, `neededClientBackdropStages == 1`.

---

## 3. Escala por Output (`primaryOutputScale`) e DPR Fracionário (`ARQ-11`)

- **`WaylibOutputAdapter.{hpp,cpp}`:**
  - Adicionados `Q_PROPERTY(qreal primaryOutputScale READ primaryOutputScale NOTIFY primaryOutputScaleChanged)` e `Q_INVOKABLE qreal outputScale(WOutput *output) const`, atualizados em `syncPrimaryOutputSize()` e `reset()`.
- **`ValoInternalWindowBackdropV2.qml` e `WaylibNestedShell.qml`:**
  - Adicionada `property real devicePixelRatio: Screen.devicePixelRatio` em `ValoInternalWindowBackdropV2.qml` (usada em `rearCapture` e `compositeGrab`), vinculada a `renderWindow.devicePixelRatio` em `WaylibNestedShell.qml`.
- **`ValoBackdropProviderV2::createSyntheticBackdrop(const QSize &size, qreal dpr)`:**
  - Passa a escalar o buffer de fallback por `window->effectiveDevicePixelRatio()` e aplicar `img.setDevicePixelRatio(safeDpr)`.

---

## 4. Testes, Build Incremental e Smoke Test

- **Novos testes adicionados:**
  - [`tests/unit/tst_ValoBackdropBlurV2.cpp`](../../tests/unit/tst_ValoBackdropBlurV2.cpp): `testSharedDualKawaseCacheAndFractionalDpr()` valida `createSyntheticBackdrop(200x100, 1.5)` → `300x150` (`DPR 1.5`), compartilhamento de pipeline entre 2 `ValoBackdropProviderV2` (`sharedCacheHits() > 0`, `activeSharedPipelines() == 1`) e limpeza total (`activeSharedPipelines() == 0`).
  - [`tests/compositor/tst_WaylibBackend.cpp`](../../tests/compositor/tst_WaylibBackend.cpp): valida `neededClientBackdropStages == 0` com 0 e 1 cliente, `neededClientBackdropStages == 1` com 2 clientes, `primaryOutputScale() > 0.0` e `ValoInternalWindowBackdropV2` com `devicePixelRatio: 1.5`.
- **Build incremental (`build/waylib`, `Release`, `-Werror`, `-DSGE_ENABLE_WAYLIB_BACKEND=ON`):** **`13.21 s`** (`real 13.21`).
- **Testes direcionados (`7/7` aprovados, `9.57 s`):** `tst_resource_leak_audit`, `tst_valo_glass`, `tst_valo_glass_shader_v2`, `tst_valo_glass_rendering_v2`, `tst_valo_backdrop_blur_v2`, `tst_valo_gpu_blur_pipeline_v2`, `tst_waylib_backend`.
- **Suíte completa CTest:** **`61/61` aprovados (`100% tests passed, 0 tests failed out of 61`, `42.68 s`)**.
- **Smoke test nested ao vivo (`./build/waylib/systalia_waylib_nested --socket sge-nested-poc --auto-quit-ms 3500`):** **`RC=0`**, `[SGE-BACKDROP-V2] REAL TEXTURE ATIVA: size=1280x760`, `[SGE-BACKDROP-V2] Blur GPU executado com sucesso! outRhi=0x13c7e350` compartilhado entre frames.

---

## 5. Prontidão para a Etapa 4 do Blueprint

Com `sge_graphics_v2` desacoplado, cache Dual-Kawase compartilhado, pool sob demanda e suporte a DPR fracionário validados em 61/61 testes, o projeto está pronto para a **Etapa 4 do Blueprint (`sge_compositor_waylib` e Extração da Lógica de Window Management do QML para C++ — `ARQ-04`, `ARQ-12`, `ARQ-13`)**.
