# Module: Renderer

- **Type:** shared library (`Source/Renderer/meson.build`), public `Depends` on
  `Core` and `Scene` (Maths types are part of Core, not a separate module);
  private `Depends` on `RHI`, `RHIOpenGL` via the
  `PrivateDepends` Meson key.
- **Status:** built. Listed after `RHIOpenGL` in `ModuleNames`
  (`Source/meson.build`) so the private backend dependency resolves.
- **Role:** backend-neutral consumer of immutable Scene snapshots and producer
  of portable submissions on one dedicated render thread. `Renderer/Public`
  contains no RHI type; RHI, backend selection, adapters, swapchain and the
  render graph implementation live in `Renderer/Private`.

## Boundary contract

- `Public/` exposes neutral values (`FRenderExtent3D`, `ERenderFormat`,
  `ERenderShaderFormat`, `ERenderResourceState`, `ERendererError`, …), opaque
  resource refs (`FRenderTextureRef`, `FRenderPipelineRef`, …), `IRenderFeatureHost`,
  `IRenderFeature`, `IRenderFrameBuilder`, `IRenderCompiledFrame`,
  `IRenderPassEncoder`, `FNativeWindowHandles`, `ERendererBackend` and the
  `FRenderer` facade.
  The render executor is internal: `FRenderExecutorDesc`
  (`Private/Renderer/Execution/RenderExecutor.hpp`) carries the bounded
  command capacity and the initial extent applied on the render thread.
- `FRendererDesc` has **no** device, adapter or swapchain; it accepts the shared
  optional native handles and `ERendererBackend` directly. Only the private
  OpenGL backend adapter translates these values to its backend-local ABI.
- `FRenderFrameStatus` includes the extent applied on the render thread. Runtime
  promotes it on the game thread before emitting status/resize callbacks.
- Facade failures are structured: `FRendererError { ERendererError Code, FString Message }`
  (the enum remains the stable category). Internal layers keep `FRHIError`/`FRenderError`
  and convert exactly once via the `ConvertError` overloads in
  `Private/Renderer/Execution/RenderErrorConversion.hpp`. Per-frame diagnostics travel in a
  separate promoted channel (`FRenderer::GetLastError()`, triple-buffered in the executor)
  so `FRenderFrameStatus` stays trivially copyable; Runtime logs each distinct frame
  failure signature once. `Renderer/Public` still contains no RHI type.
- `FRenderer` is a PIMPL: `TUniquePtr<FRendererSession>` holds every RHI object.
  The session is the `IRenderCommandHandler` on the render thread; the facade
  exposes only `RequestStop`/`Join` for shutdown. Execution is split by owned
  state under `Private/Renderer/Execution/`: `RendererSession` (composition and
  control plane), `RenderFrameLoop` (one frame — the only writer of
  `FRenderFrameStatus`), `RenderFrameChannel`, `RenderTarget`, `RenderPresenter`,
  `RenderReadback`, `RenderForwardPass`, `RenderBarrierCache` and
  `RenderFrameResources`, each constructed through a static `Create` with a
  paired `.cpp`. `FRendererAssets` keeps control-time registration
  (`RegisterGeometry`, `RegisterMaterial`, `UploadPending`), the live material
  registry, dynamic upload/release and proxy synchronization.
- `IRenderCompiledFrame::RecordPass` takes `const TOptional<FRenderBindingSetRef>&`: an empty
  optional binds nothing and is valid only when the pipeline layout declares no binding set. The
  compiled-frame adapter enforces this from `FRenderPipelineObject::BindingLayoutCount` (captured
  from the pipeline layout at creation) and fails the record instead of drawing with a stale or
  absent set.
- `IRenderFeature::Resize`/`Commit` have default no-op bodies (`Inline/RenderFeature.inl`);
  features owning extent-sized resources must override `Resize` (documented on the hook).
- `FForwardInlineConstants` (Public `RenderFrameContracts.hpp`) is the single C++
  source of the forward inline layout (View/Projection/World, 192 bytes);
  `static_assert`s pin every offset and `RenderForwardPass` writes through
  `offsetof` instead of restating magic numbers. ShaderCompiler's
  `ValidateForwardShaderProgram` checks the GLSL side against the same layout.
- `FRenderer::RegisterGeometry`/`RegisterMaterial` are control-time, before `Start`: span
  data is copied into pending storage (bounded by the session asset capacity per kind) and
  uploaded/activated at `Start`. After `Start`, `RequestCreateGeometry/Material` and
  `RequestReleaseGeometry/Material` queue owning payloads into an ordered session inbox
  drained at the head of every render command (FIFO); a rejected wake-up marker (`QueueFull`)
  never loses the item, and dynamic creation failures are drained through
  `DrainAssetFailures()` as `FRenderAssetFailure` values. Runtime creation topics replay the
  CPU registry into these same entry points at `OpenSession`.
- `FRenderGeometryAssetDesc::Colors` is optional (empty = white per position, otherwise one
  color per position); uploads interleave position+color into `FRenderGeometryVertex`, the
  single layout shared by `RenderAssetRegistry` and the built-in forward pass. The pass
  resolves geometry and material separately per proxy (missing geometry skips with a
  log-once diagnostic; missing material falls back to the pinned session-default pipeline),
  binds the cached pipeline per `(shared shader set identity, ERenderCullMode)` key, writes
  View/Projection right after each bind and each visible proxy's World matrix at
  inline-constant offset 128 before its draw (`FRenderShaderSet` layout contract, 192 bytes
  minimum), so clients draw through the built-in with no custom feature. Cache entries are
  evicted at asset-inbox drain when no registered material references their key (the pinned
  default never evicts); authored culling reaches `Rasterizer.Cull` with an explicit
  counter-clockwise front face. With no explicit session shader set, the first registered
  material seeds the built-in pass on the render thread and its default pipeline stays pinned;
  this also covers materials created after `Start`. Frame status exposes mesh/proxy/draw counts,
  proxy rejections and camera/forward/custom-feature availability for observable blank-frame
  diagnostics.
- `Frame/RenderAssetTypes.hpp` (public) keeps `ERenderAssetError`, `ERenderCullMode`,
  `FRenderGeometryAssetDesc`, `FRenderMaterialAssetDesc`, `FRenderAssetFailure`/
  `ERenderAssetKind` and the shared `ValidateRenderGeometry` span validator (first barrier;
  the device registry re-validates as second barrier); `FRenderGeometryAsset` and
  `Frame/RenderAssetRegistry.hpp` are private.
- `Graph/RenderGraph*` and `Graph/CompiledRenderGraph.*` (under
  `Renderer/Private/Renderer/`) are private. Clients implement `IRenderFeature`
  instead.
- Barrier state (Committed/Pending) is owned and committed in
  `Private/Renderer/Backend/RenderFeatureHost.cpp`; features declare intent only and
  never carry transition arrays.
- `IRenderFeatureHost::GetCapabilities().bSoftwareAdapter` is a neutral `Bool`
  letting clients detect software adapters (e.g. to lower render resolution).

## Tests and benchmarks

- The Null backend stays in RHI `Tests`; `RHINullTestSupportSources`,
  conformance/private include dirs and `BenchmarkTestDependency` are preserved
  in `Source/Renderer/meson.build`.
- Tests inject a device through the internal hook in
  `Private/Renderer/Backend/StartWithTestDevice.hpp` (`StartWithTestDevice`), which also
  accepts an optional swapchain for presentation tests. No device type appears
  in `Public/`.
- `RHINullTestSupportSources` are linked only into tests/benchmarks; production
  Renderer code includes only `RHI/Public` from `Renderer/Private`.

## Notes for agents

- `-Werror` plus `-Wconversion`/`-Wsign-conversion`: map enums with explicit
  switches, never cross-family `static_cast`.
- Windowed OpenGL presentation is not available in headless CI (EGL
  surfaceless); use the headless/readback path for validation.
