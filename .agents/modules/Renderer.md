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
  control plane), `RenderFrameLoop` (one frame: the only writer of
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
- **Extended extension API (neutral, no RHI type):** `IRenderFeatureHost::CreateBuffer`
  (`FRenderBufferDesc{Size, Usage}`; `ERenderBufferUsage` Vertex/Index; CPU-writable upload memory),
  `WriteBuffer` (bounds-checked) and `WriteTexture` (one control-time staging submit; the texture ends in
  `ShaderResource`, so call it from `Initialize`/`Record` only after the in-flight frame completed, which the
  loop guarantees). `FRenderGraphicsPipelineDesc` gained `VertexAttributes`/`VertexStride` (slot 0; empty =
  vertex pulling as before), `Blend` (`ERenderBlendMode` Opaque/PremultipliedAlpha/Additive) and
  `bDynamicScissor`; `ERenderFormat` gained `R8Unorm`/`RG32Float`, `ERenderLoadOp` gained `Load`.
  `IRenderPassEncoder` gained `SetVertexBuffer`, `SetIndexBuffer` (UInt32), `SetScissor` and `DrawIndexed`.
  `IRenderCompiledFrame::RecordPassScope` runs a caller body inside one render pass (`RecordPass` delegates to it).
- **Post-features:** `FRendererDesc::PostFeatures` / `FRenderer::RequestAddPostFeature` /
  `RequestRemovePostFeature` (`FRenderPostFeature{Name, Order, Feature}`). They are recorded after the main
  content (default pass, path tracing or the custom `Feature`) and before the readback, stably ordered by `Order`
  (ties keep registration order), in `Load` mode on the final target so the path tracing accumulation is never
  touched. Names are unique (`InvalidState`); additions/removals cross the asset inbox, the loop completes the
  in-flight frame first, an `Initialize`/`Record` failure is named after the feature and a failed runtime
  addition drains as an `ERenderAssetKind::PostFeature` failure. They survive technique switches and are
  resized/committed with the target. Implemented by the private `FRenderPostFeatureChain`.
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
- Session shading technique: `FRendererDesc::Technique` (`ERenderTechnique::Raster` default
  or `PathTracing`) is the starting technique; `FPathTracingDesc` budget and `FRenderEnvironment` state live in
  `Execution/RenderFrameTypes.hpp` (both validated at their frontiers, `Validate()` bodies in
  `Inline/RenderFrameTypes.inl`). `FRenderer::RequestEnvironmentUpdate` validates synchronously,
  stores control-time before `Start` (mirroring `RegisterGeometry`) and otherwise crosses the
  ordered asset inbox (`EnvironmentUpdate` item drained before the next frame). A generation bump
  caps the PT history (it never discards it); camera motion never rebuilds the scene.
  `FPathTracingDesc::bDenoise` (default true) enables the spatial denoiser and `bAutoExposure`
  (default false) scales `Exposure` by an estimate from the sun and sky radiance.
- **Live technique switch** (`FRenderer::RequestTechnique( Technique, FPathTracingDesc )`): the
  session allows `FRendererDesc::AllowedTechniques` (`ERenderTechniqueMask`, always including the
  starting technique; default `None` = starting technique only, i.e. the former immutable session).
  Allowing path tracing is a Start-time promise: `PathTracingShaders` must be present
  (`InvalidDesc` otherwise) and the asset registry retains CPU geometry copies so a later flatten
  never lacks data; allowing raster prepares the forward pass eagerly when `Shaders` is explicit
  (otherwise the first material seeds it, as before). The request is validated synchronously
  (`NotRunning`, `InvalidDesc` for an undefined technique or budget, `CapabilityUnsupported` outside
  the allowed set, `InvalidState` with a custom `IRenderFeature`) and crosses the ordered asset inbox
  (`EAssetInboxKind::TechniqueChange`). On the render thread `FRenderFrameLoop::SwitchTechnique`
  completes the in-flight frame (`CompleteInFlightFrame`, shared with `Resize`; a switch waits up to 15 s
  where a resize waits 1 s, since the first path tracing frame may sit in the driver compiling its programs), builds the new
  `FRenderPathTracingPass` through `FRenderFrameResources::CreatePathTracingPassIfNeeded` *before*
  releasing the old pass (a failure keeps the previous technique and is drained as an
  `ERenderAssetKind::Technique` failure whose id is the requested technique) or resets the pass to
  fall back to the retained forward pass. The technique in effect is "path tracing exactly while its
  pass exists"; `FRenderFrameStatus::Technique` mirrors it (stamped at the head of every render
  command) and `bHasForwardPass` is false while path tracing runs. A fresh pass has no history and
  flattens the retained geometry on its first frame, so no explicit scene rebuild exists; a switch to
  PathTracing with a new budget (or the same technique again) restarts the accumulation. The device,
  swapchain and extent are untouched. Coverage: `FTechniqueSwitch_Null.*` (Raster/PathTracing
  round trips, draw counts, sample reset, rejections, failure reporting) in
  `PathTracingPassTests.cpp` and `FTechniqueSwitch_OpenGL.*` (real pixels in both directions) in
  `PathTracingOpenGLTests.cpp`; the shared Source-format forward program is
  `Tests/Integration/Frame/ForwardTestShaders.hpp`.
- Materials are strict XOR: exactly one of `Shaders` (raster) or `Surface` (`FSurfaceDesc`,
  principled subset in `Frame/RenderAssetTypes.hpp`, no anisotropy without tangents). Under
  Raster a surface material draws through the pinned session-default pipeline directly (its
  culling is ignored until a raster constant path exists). Geometry gained optional `Normals`
  (empty = flat face normals in PT; otherwise finite, non-degenerate, one per position) and
  validation takes the named `FRenderGeometrySpans` bundle (Colors/Normals share a type).
  The device registry keeps CPU copies of positions/normals/indices for PT flattening only
  when the session technique is path tracing (raster sessions retain nothing; pending CPU
  copies are released after upload); the forward vertex layout is unchanged.
- Private PT pass (`Private/Renderer/PathTracing/`): `PathTracingBvh` is a pure-CPU builder
  over `FPTBvhTriangle` work triangles (`Bvh/PathTracingBvhTriangle.hpp`: world
  `Maths::FTriangle3f` + per-corner normals, `ExtendBounds`/`NormalKey`/`Pack` helpers) and
  the exact dedup keys of `Bvh/PathTracingBvhKeys.hpp` and their deduplicator of
  `Bvh/PathTracingBvhNormalDeduplicator.hpp`/`.cpp`, the flattener of
  `Bvh/PathTracingBvhFlattener.hpp`/`.cpp`, the binned SAH splitter
  of `Bvh/PathTracingBvhSah.hpp`/`.cpp`, the tree builder of
  `Bvh/PathTracingBvhTreeBuilder.hpp`/`.cpp` and the emissive extractor +
  CPU trace of `Bvh/PathTracingBvhEmissiveExtractor.hpp`/`.cpp` /
  `Bvh/PathTracingBvhTrace.cpp` (`FPTScene::InterpolateNormal` inline in
  `Bvh/Inline/PathTracingBvh.inl`)
  (degenerate/non-finite filtering, exact `(position bits, normal bits)` normal dedup — the
  sort carries each corner's flat index, a key-only sort scrambles every normal index, pinned
  by `PathTracingBvhTests`), binned-SAH BVH (16 centroid bins, median-split fallback on
  degenerate centroid extents) with adjacent-child depth-first emission, packed 48B
  triangles + separate normal-index SSBO; generic transforms/ray queries come from Core Maths —
  `Maths::TransformPoint`/`TransformNormal`/`Determinant3`, `FAabb3f`, `IntersectsRay`,
  `IntersectRayTriangle` — while this module keeps only the PT fallback policies around them)
  feeding `RenderPathTracingPass`. The pass consumes a **precompiled**
  `FRenderPathTracingShaderSet` (`FRendererDesc::PathTracingShaders`, public contract in
  `Frame/RenderFrameContracts.hpp`: bytecode per stage, format, inline size ≥ 256 bytes (the
  OpenGL inline-constant maximum: the frame block is full), six scene-buffer slots, three sorted
  accumulate-stage sampler slots and three sorted post-stage sampler slots); it never loads or compiles GLSL itself —
  ShaderCompiler's `FShaderProgramLoader::LoadPathTracingShaderSet` compiles the three stages
  owned by the `Shaders` module (`Private/Lumen/PathTracing/` roots + `Public/Lumen/`
  libraries) from a declarative `FPathTracingProgramDesc` (directory scan, zero shader filenames
  in C++) and `ValidatePathTracingShaderProgram` pins the contract against the same public
  constants. Test/benchmark consumers link ShaderCompiler through the
  `ExtraTestDepends`/`ExtraBenchmarkDepends` module keys (module dependency direction stays
  ShaderCompiler → Renderer); packaged GLSL reaches them via `TestBuildDepends` /
  `BenchmarkPackagedShaders`. The GLSL honours the documented include-once-per-stage contract:
  stage roots include the interface layout headers (`FrameParams`/`SceneBuffers`) exactly once
  before any PT library, because the expander is verbatim and reflection does not evaluate
  include guards. Pass feature set: ordered BVH traversal (nearer child first via AABB entry
  distance, missed children culled at push; closest, any-hit and glass-transmittance queries),
  cone-NEE sun + emissive triangles sampled in proportion to their power (CDF built by
  `ExtractEmissives`), one shadow ray per vertex (the sun or an emitter is picked first and the
  pick probability enters both light pdfs), one-sample-MIS BSDF over metal/coat/dielectric-specular/diffuse/glass lobes
  with GGX visible-normal sampling and height-correlated Smith G2, power-heuristic MIS between
  light and BSDF sampling, path regularization and an indirect luminance clamp (conductor/diffuse
  lobes reject samples against the geometric normal: authored winding must be CCW from outside),
  analytic sky + cloud slab (domain-warped gradient noise standardised through a logistic normal
  CDF so `CloudCoverage` is the covered sky fraction, Beer-Lambert opacity over the slanted slab,
  horizon fade, sun-and-sky shading on the same radiometric scale as the ground).
  **Temporal and denoise chain** (one frame = trace + `DenoiseWaveletPassCount` (5) à-trous passes
  + resolve, so a traced frame issues 7 draws, a converged one 1; `bDenoise = false` gives 2/1):
  the trace stage writes four MRT targets (`PathTracingTargets`: ping-pong RGBA32F colour with the
  history length in alpha, ping-pong RGBA32F geometry = octahedral normal, camera distance (0 =
  sky) and second moment of the albedo-demodulated luminance, RGBA16F albedo, ping-pong RGBA16F
  short history = radiance averaged over at most 4 samples with its purity in alpha; the wavelet passes
  ping-pong between two RGBA16F filter targets holding demodulated lighting and its standard
  deviation) and reprojects the
  previous frame through the previous camera carried in the frame block (bilinear taps validated
  by normal, tangent-plane distance and point distance in pixel footprints, a 3x3 search around
  the projection when all four fail so moving silhouettes keep their history, identity texel when
  the camera is still). Purity is the share of a texel's average that comes from the surface its
  geometry stores: a still camera blends both sides of a silhouette, and a moving camera keeps
  such a texel's history only in proportion to its purity, so an emitter's rim is never stamped on
  the floor behind it. Once the view or the lighting changed, the long average is clamped to the
  mean ± 1.5σ of the pure short averages around its reprojection (history rectification), and
  restarts at 4 samples when the clamp moved it noticeably; a still scene is never clamped, so it
  converges unbiased. While the camera moves, every surface also keeps at most as many frames as
  fit in a view turn of half the GGX alpha of its sharpest lobe, so glossy highlights and grazing
  sheen do not slide behind the view. Primary surfaces
  are replaced through mirrors and glass (up to 3 hops) so reflections reproject; while the camera
  moves, a surface whose look follows the view (sharp metal, clear coat, anything seen through
  refraction) keeps a shorter history (down to 3 samples) so its reflections do not trail. When the
  environment changed (`HistoryFlagLightingChanged`, set from `FTemporalAccumulationState::HasLightingChanged`),
  a pixel showing the sky (directly or through mirrors and glass) or a sharp reflection keeps at most 3
  samples and drops them when they are 1.5x brighter than the new sample (the HDR sun disc otherwise
  leaves a trail of saturated copies), and a glossy surface keeps a history shrunk by its light
  dependence; diffuse surfaces keep the `LightingHistoryLimit` cap. The post stage
  runs edge-stopped à-trous wavelet passes (step 1..16, normal / tangent-plane (in pixel
  footprints) / luminance-variance weights, 7x7 spatial variance while the history is short) on
  the demodulated signal, then remodulates,
  exposes, applies ACES + sRGB and dithers. `TemporalAccumulation` discards history only on
  scene (`FPTSceneChangeTracker` compares the mesh records and the transform each mesh addresses only:
  the camera actor's transform is in the snapshot too, and comparing it rebuilt the BVH and dropped
  the history on every frame of a camera move), projection, extent, bounce, `bAccumulate` or sky-override changes; a camera move caps it
  at `CameraHistoryLimit` (32) and an environment change at `LightingHistoryLimit` (8), both also
  bounded by half of `TargetSamples` so tracing always resumes after a change.
  `Status.ExtensionFrameCount` mirrors the sample count; camera-basis and analytic-sky
  extraction live in `PathTracingCamera`/`PathTracingSky`, and the packed scene is uploaded
  verbatim through one shared `FStorageBufferSpec` table with no byte-copy layer. SSBO capacity
  is checked against `FRHILimits::MaxBufferSize` (16 MiB fallback when unreported) before
  creation; overflow is a named `CapacityExceeded`, never a fallback scene.
  The uniform-sky override used by the white-furnace oracle is a private pass member armed only
  via `SetUniformSkyOverrideForTest` (white-box tests through `FRendererInternalAccess`), never
  by `RequestEnvironmentUpdate`; it replaces sky and clouds but keeps the sun params.
- `Graph/RenderGraph*` and `Graph/CompiledRenderGraph.*` (under
  `Renderer/Private/Renderer/`) are private. Clients implement `IRenderFeature`
  instead. `Graph/RenderGraphTopologicalSorter` is a thin adapter over Core's
  `Algo::TopologicalSort`: the full run passes ordinals unchanged, the active-only run compacts
  the counted (dependency-closed) active set to dense indices and translates the result back;
  on a cycle it reports the first blocked pass and its first dependency.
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
- PT coverage: `Tests/Functional/Frame/PathTracingBvhTests.cpp` (builder vs brute force,
  filtering, capacity, mirror/skew normal transforms, exact normal-index mapping after dedup),
  `Tests/Functional/Frame/PathTracingSceneChangeTrackerTests.cpp` (transforms no mesh addresses, such
  as the camera's, never count as a scene change; mesh transform, flags, material and asset revision do),
  `Tests/Functional/Frame/PathTracingTemporalAccumulationTests.cpp` (lighting/camera caps, discard and the
  lighting-changed flag),
  `Tests/Integration/Frame/`
  `PathTracingPassTests.cpp` (Null: sample-count growth, capped history on environment and camera
  changes, per-frame draw count of the denoise chain, stabilization, budget and
  environment rejection, raster surface-material guard) and `PathTracingOpenGLTests.cpp`
  (headless 64x64 radiometry: sphere shadow, variance decay, white furnace, analytic Lambert
  sun-only, specular sun disc, degenerate-triangle robustness; the real GLSL is compiled once
  per binary through ShaderCompiler's loader from the packaged `Lumen/` tree beside the test
  executable, and the frame pump re-requests the pending frame index because a still-running
  previous frame drops the command — the fresh request re-arms the completion probe).
- PT perf gate (`Benchmarks/Frame/PathTracingBenchmarks.cpp`, OpenGL, 1280x720, 1 spp, 8
  bounces, demo scene): frame time is measured as steady-state timeline-completion throughput
  (32 completions per iteration after an 8-completion warmup) because per-frame status signaling
  bills a carrier frame per measurement (~2 cycles). Measured on the dev workstation's AMD
  Radeon integrated GPU (OpenGL 4.6, Release): ~21 ms/frame before the denoise chain (commit
  dfca8a0e), ~36 ms/frame with it (trace with MRT history and reprojection, MIS next-event
  estimation, warped-noise clouds, 5 wavelet passes ≈ 8 ms): **above the ≤ 33 ms MVP gate**
  (plan §8). `bDenoise = false` saves the wavelet passes; `RenderScale` and `MaxBounces` remain
  the main budget knobs. When running the benchmark binary by hand, its `Lumen/` shader tree sits beside the
  executable but its DLLs resolve through `PATH` — put the matching build tree's `Private/`
  directory first or the measurement silently loads the other tree's libraries.
- `RHINullTestSupportSources` are linked only into tests/benchmarks; production
  Renderer code includes only `RHI/Public` from `Renderer/Private`.

## Notes for agents

- `-Werror` plus `-Wconversion`/`-Wsign-conversion`: map enums with explicit
  switches, never cross-family `static_cast`.
- Windowed OpenGL presentation is not available in headless CI (EGL
  surfaceless); use the headless/readback path for validation.
