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
  `FRenderFrameStatus`), `RenderFrameChannel`, `RenderGpuTimer`, `RenderTarget`, `RenderPresenter`,
  `RenderReadback`, `RenderForwardPass`, `RenderBarrierCache`, `RenderPassTargets` and
  `RenderFrameResources`, each constructed through a static `Create` with a
  paired `.cpp`.
  **Phases of a frame.** `FRenderFrameLoop` consumes the snapshot, then runs `SyncProxies`, `RecordFrame` and
  `SubmitFrame`. `RecordFrame` calls `RecordContent` (the technique in effect, through FXAA when it is active) or
  `RecordFeatures` (the main feature, then the post features). A phase returns its error; `Check` ends the frame with it
  once, in one place, and `CheckLogged` also logs the ones the next successful frame would hide. A new phase does the same:
  it never writes `FRenderFrameStatus::Result` itself.
  **Frame pacing.** `RenderFrameChannel` records in two command lists that take turns. A path traced session on the
  screen lets the GPU keep one frame ahead (`FRenderFrameLoop::GetBlockingValue`): everything such a frame draws from is
  written by the command stream. Forward pass, features and readback may write from the CPU what the previous frame still
  reads: they wait for it. A frame asked for while the GPU is busy is kept, not dropped (only the newest one), and
  recorded as soon as it can be: when no command is left, the executor calls `IRenderCommandHandler::HandleIdle`, which
  waits on the timeline in steps of at most 10 ms. The image is presented right after its submission; the queue orders
  the two, so neither a semaphore nor a CPU wait stands between them. `FRendererAssets` keeps control-time registration
  (`RegisterGeometry`, `RegisterMaterial`, `UploadPending`), the live material
  registry, dynamic upload/release and proxy synchronization.
- **Measured time and memory.** `FRenderFrameStatus` only adds up (nanoseconds and frames, integers so that it stays
  ordered); a reader compares two statuses, as the `Debug` service of Runtime does.
  - `RenderGpuTimer` writes one timestamp before and one after the commands of a frame, in a pair of queries per
    `FRenderFrameChannel` slot, and reads them in `CompletePrevious` without ever waiting. A frame whose timestamps are
    late, refused, unsupported or 0 (the backend gave up on it) is not measured, and is rendered all the same. After a frame that was not submitted,
    `Discard` resets the pool: a query the GPU will never write would otherwise stay reserved.
  - `RenderBusyNanoseconds` covers snapshot, recording and submission. The waits for the GPU, `Acquire` and `Present`
    are left out. Resource creation on the GL thread is a synchronous call and is counted.
  - `LastPresentIntervalNanoseconds` and `PreviousPresentIntervalNanoseconds`: two images can be presented between two
    ticks of the engine, and a slow one must not hide behind the next.
  - `VideoMemoryBytes` is `IRHIDevice::GetResourceBytes`; `VideoMemoryTotalBytes` comes from the adapter (0 = unknown).
- `IRenderCompiledFrame::RecordPass` takes `const TOptional<FRenderBindingSetRef>&`: an empty
  optional binds nothing and is valid only when the pipeline layout declares no binding set. The
  compiled-frame adapter enforces this from `FRenderPipelineObject::BindingLayoutCount` (captured
  from the pipeline layout at creation) and fails the record instead of drawing with a stale or
  absent set.
- **Extended extension API (neutral, no RHI type):** `IRenderFeatureHost::CreateBuffer`
  (`FRenderBufferDesc{Size, Usage}`; `ERenderBufferUsage` Vertex/Index; CPU-writable upload memory),
  `WriteBuffer` (bounds-checked) and `WriteTexture` (one control-time staging submit; the texture ends in
  `ShaderResource`, so call it from `Initialize`/`Record` only after the in-flight frame completed, which the
  loop guarantees). `IRenderPassEncoder` binds vertex and index buffers (UInt32 indices), sets the scissor and draws,
  indexed or not, one or more instances. `IRenderCompiledFrame::RecordPassScope` runs a caller body inside one render pass
  (`RecordPass` delegates to it).
- **Pipeline state** (`Execution/RenderPipelineState.hpp`, fields of `FRenderGraphicsPipelineDesc`). The defaults draw
  filled triangles from both sides, without depth, over what the target holds.

  | Field | Default | Values and limits |
  | --- | --- | --- |
  | `Topology` | `TriangleList` | `PointList`, `LineList`, `LineStrip`, `TriangleList`, `TriangleStrip`. No patches: the OpenGL backend refuses them. |
  | `VertexAttributes`, `VertexStride`, `InstanceStride` | empty, 0, 0 | Strides are in bytes. An attribute whose `Rate` is `Instance` reads the buffer bound with that rate. The stride of every rate in use must be nonzero. No attributes means vertex pulling. |
  | `Rasterizer.Fill` | `Solid` | `Solid`, `Wireframe`, `Point`. |
  | `Rasterizer.Cull` | `None` | `None`, `Front`, `Back`. |
  | `Rasterizer.FrontFace` | `CounterClockwise` | Winding on the screen: `CounterClockwise`, `Clockwise`. |
  | `Rasterizer.bDepthClip` | true | False flattens the geometry outside the near and far planes onto them. |
  | `Rasterizer.DepthBiasConstant`, `DepthBiasSlope` | 0, 0 | In smallest steps of the depth format, and per unit of depth slope. Positive moves a reversed depth nearer. |
  | `Depth.Format` | `Unknown` | `Unknown` for a pass without depth, else `D16Unorm` or `D32Float`. |
  | `Depth.bTest`, `Depth.bWrite` | false, false | The test needs a format, and the write needs the test: any other combination is refused. |
  | `Depth.Compare` | `GreaterEqual` | The eight usual functions, from `Never` to `Always`. |
  | `Blend` | replaces the target | Factors and operation of the color and of the alpha, and the channels written. Presets: `FRenderBlendState::PremultipliedAlpha()`, `Additive()`. Applies to every color format. |

  A pass declares its depth texture as `DepthWrite` (`Write`) or `DepthRead` (`Read`), and gives it to `RecordPassScope` as
  an `FRenderDepthAttachment{View, LoadOp = Clear, StoreOp = Store, ClearDepth = 0}`. The texture must be at least as large
  as the target. A later pass samples it as `ShaderResource`, compared by the sampler when `FRenderSamplerDesc::Compare`
  is set. `SetVertexBuffer` takes an offset in bytes, which is also how a draw starts from a later instance.
  Not exposed: stencil, so no combined depth and stencil format, and multisampling, which a feature could not resolve.
- **One translation to the RHI** (`Private/Renderer/Backend/RenderRHIConversion`). `ToRHI` has one overload per public type.
  A value the RHI does not know is an `InvalidArgument` error that names the type and the number, never a default. The feature
  host and every pass share it, along with `CreateRHIShader`, `CreateRHIGraphicsStages` (both stages of a program) and
  `CheckShaderSupport`, which refuses a shader format or a size of inline constants the device lacks before anything is
  created. A new public value goes there, and `RenderRHIConversionTests.cpp` checks every enumerator by name.
- **Depth convention** (`Frame/RenderSceneDepth.hpp`, the only place that states it). Depth is reversed: 1 on the near plane,
  0 on the far plane, stored in `D32Float`, cleared to `SceneDepthClear` and tested with `SceneDepthState`, or with
  `SceneDepthTestState` by what is hidden by the scene and must not hide anything itself (glass). A floating point
  depth is precise near 0, where a perspective puts everything that is far. Cameras keep the classic clip depth, in
  [-w, w]: `ToDeviceProjection` converts it when the renderer writes the constants, so a shader applies `Projection` as is.
  Without the conversion, a device whose clip depth is [0, w] drops everything nearer than about twice the near distance.
  The path tracer casts rays and does not use it.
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
  source of the forward inline layout (View/Projection/World, 192 bytes; `Projection` is the device one);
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
  color per position) and so are `Normals` (empty = the registry derives area weighted vertex normals).
  Uploads interleave position, color and normal into `FRenderGeometryVertex`, the single layout shared by
  `RenderAssetRegistry`, the forward pass (position, color) and the raster surface pipelines (position, normal). A pipeline
  names the members it reads (`MakeGeometryVertexLayout( { ERenderGeometryAttribute::Position, ... } )`; the value of an
  enumerator is its input location) and `RecordGeometryDraw` binds and draws a mesh: no pass writes an offset or a stride. The pass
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
- `Frame/RenderAssetTypes.hpp` (public) keeps `ERenderAssetError`,
  `FRenderGeometryAssetDesc`, `FRenderMaterialAssetDesc`, `FRenderAssetFailure`/
  `ERenderAssetKind` and the shared `ValidateRenderGeometry` span validator (first barrier;
  the device registry re-validates as second barrier); `FRenderGeometryAsset` and
  `Frame/RenderAssetRegistry.hpp` are private. Both descriptions have a `Validate()` that covers the whole asset
  (identifier, spans or surface, culling mode): registration before `Start` and live creation call it, so an asset is
  accepted or refused with the same message either way. `ValidateTechnique` and `ValidateTechniqueMask`
  (`Execution/RenderFrameTypes.hpp`) do the same for a session and for a switch.
- Session shading technique: `FRendererDesc::Technique` (`ERenderTechnique::Raster` default
  or `PathTracing`) is the starting technique; the `FRenderEnvironment` state lives in
  `Execution/RenderFrameTypes.hpp` (validated at its frontier, `Validate()` body in
  `Inline/RenderFrameTypes.inl`). `FRenderer::RequestEnvironmentUpdate` validates synchronously,
  stores control-time before `Start` (mirroring `RegisterGeometry`) and otherwise crosses the
  ordered asset inbox (`EnvironmentUpdate` item drained before the next frame). A generation bump
  caps the PT history (it never discards it); camera motion never rebuilds the scene.
- **Settings** (`Execution/RenderSettings.hpp`): one `FRenderSettings` holds everything that can be tuned in the image,
  for both techniques. The configuration, a session, the console and the mods all use it. `FRendererDesc::Settings`
  starts the session, `FRenderer::RequestSettings` replaces them while it runs, and `FRenderer::GetSettings` returns the
  last ones accepted. `Validate()` names the first value out of range, the value and the range
  (`PathTracing.MaxBounces is 40: it must be in [1, 32].`).

  | Setting | Default | Range | Meaning |
  | --- | --- | --- | --- |
  | `Image.RenderScale` | 1 | (0, 1] | internal resolution relative to the output |
  | `Image.Exposure` | 1 | > 0 | linear exposure before tone mapping |
  | `Image.bAutoExposure` | false | | multiplies `Exposure` by an estimate from the sun and sky radiance |
  | `AntiAliasing.Method` | `MSAA` | `None`, `FXAA`, `MSAA`, `TAA` | see [Anti-aliasing](#anti-aliasing) |
  | `AntiAliasing.Samples` | 4 | 2, 4, 8, 16, up to the device limit | coverage samples of MSAA |
  | `AntiAliasing.Fxaa.EdgeThreshold` | 0.125 | [0.03, 0.5] | smallest contrast that counts as an edge |
  | `AntiAliasing.Fxaa.Subpixel` | 0.75 | [0, 1] | softening of details thinner than a pixel |
  | `AntiAliasing.Taa.JitterSamples` | 8 | [2, 32] | distinct positions sampled inside a pixel |
  | `AntiAliasing.Taa.Blend` | 0.1 | (0, 1] | weight of the new image |
  | `AntiAliasing.Taa.ClampSigma` | 1.25 | [0.5, 4] | deviations from its neighbours a past colour may keep |
  | `AntiAliasing.Taa.CutDistance` | 2 | > 0 | metres the camera moves in one image to restart the history |
  | `AntiAliasing.Taa.CutAngle` | 30 | (0, 180] | degrees the camera turns in one image to restart the history |
  | `Shadows.bEnabled` | true | | raster only |
  | `Shadows.Resolution` | 2048 | power of two in [256, 8192] | side of one cascade in texels |
  | `Shadows.Cascades` | 4 | [1, 4] | shadow maps the distance is split into |
  | `Shadows.Distance` | 100 | > 0 | metres past which nothing is shadowed |
  | `Shadows.FilterRadius` | 1.5 | [0, 4] | softness of the edges in texels |
  | `Shadows.CloudHistory` | 32 | [1, 64] | images the shadow of the clouds takes to follow the light, whatever `bEnabled`; 1 follows at once |
  | `PathTracing.MaxBounces` | 8 | [1, 32] | surfaces a path may meet |
  | `PathTracing.TargetSamples` | 2048 | 0 = never | samples per pixel after which tracing stops |
  | `PathTracing.RussianRouletteDepth` | 3 | [0, 32] | bounces before a path may end early at random |
  | `PathTracing.MaxRadiance` | 32 | > 0 | brightest indirect light one sample may bring |
  | `PathTracing.RayEpsilon` | 0.0001 | (0, 0.1] | metres a ray starts away from the surface it leaves |
  | `PathTracing.Regularization` | 0.1 | [0, 1] | least roughness (alpha) of what a path meets after a rough surface |
  | `PathTracing.bAccumulate` | true | | false traces one sample per frame, never averaged |
  | `PathTracing.bDenoise` | true | | spatial denoiser |
  | `PathTracing.bInterleave` | true | | one slot per frame (see Slots); false traces the four of them |
  | `PathTracing.History.CameraLimit` | 32 | [1, 1024] | samples a pixel keeps when the camera moves |
  | `PathTracing.History.LightingLimit` | 8 | [1, 1024] | samples a pixel keeps when the light changes |
  | `PathTracing.Denoise.PassCount` | 4 | 2, 4 | coarse wavelets: 2 blend up to 4 pixels away, 4 up to 16 |
  | `PathTracing.Denoise.LuminanceSigma` | 4 | > 0 | difference of light still blended, in deviations of the noise |
  | `PathTracing.Light.SunShare` | 0.5 | [0.01, 0.99] | share of the shadow rays sent to the sun when emitters exist too |
  | `PathTracing.Light.Candidates` | 4 | [1, 32] | emitter points compared before the first shadow ray of a path |

  `Shadows` is read by the raster pass only. With `Method` set to `MSAA`, `Samples` above what the device rasterizes
  (the lower of its colour and depth limits) is refused at `Start` and by `RequestSettings` with
  `CapabilityUnsupported`, the message naming the maximum, when the session allows raster. A change is applied by both
  passes or by neither: the raster pass prepares its resources (`PrepareSettings`), the path tracer applies, then the
  raster pass installs them (`CommitSettings`).
- **Live settings.** A request is validated synchronously, crosses the ordered asset inbox
  (`EAssetInboxKind::SettingsChange`) and lands in `FRenderFrameLoop::ApplySettings` before the next frame. The loop
  owns the settings in effect: they outlive the passes, so a technique switched to later starts from them.
  What a change costs:
  - exposure: the next image, without tracing anything again;
  - `TargetSamples`, `History`, `bInterleave`: the next frame is planned with them, the image is kept;
  - `Denoise`, or `bDenoise` turned off: every slot is filtered again within four frames, even if the target was reached
    (one more sample is traced). `bDenoise` turned on restarts the accumulation: the light it reads was not kept;
  - `MaxBounces`, `RussianRouletteDepth`, `MaxRadiance`, `RayEpsilon`, `Regularization`, `Light`, `bAccumulate`
    (`HasSameIntegrator`): the accumulation restarts;
  - `RenderScale`: the in-flight frame completes, then the targets are recreated and the accumulation restarts. If the
    device refuses them, the previous settings and targets stay, `GetSettings` goes back to them, and the failure is
    drained as `ERenderAssetKind::Settings` (id 0);
  - `Shadows.bEnabled`, `Resolution`, `Cascades`: the same, for the shadow maps, while the session allows raster;
  - `AntiAliasing.Method`, and `Samples` under `MSAA`: the same, for the scene targets and pipelines; the other
    anti-aliasing values apply from the next image;
  - `Shadows.Distance`, `FilterRadius`, `CloudHistory`: the next image.

  What stays a constant in `PathTracingConstants.hpp` or in the shaders would break the format or the result if it
  changed: group sizes, BVH depth, texture encodings, numeric epsilons, cloud physics, reprojection thresholds. A new
  value someone may want to tune goes in `FRenderSettings` instead, with its range in `RenderSettings.cpp`.
- **Live technique switch** (`FRenderer::RequestTechnique( Technique )`): the
  session allows `FRendererDesc::AllowedTechniques` (`ERenderTechniqueMask`, always including the
  starting technique; default `None` = starting technique only, i.e. the former immutable session).
  Allowing path tracing is a Start-time promise: `PathTracingShaders` must be present
  (`InvalidDesc` otherwise) and the asset registry retains CPU geometry copies so a later flatten
  never lacks data; allowing raster prepares the forward pass eagerly when `Shaders` is explicit
  (otherwise the first material seeds it, as before). The request is validated synchronously
  (`NotRunning`, `InvalidDesc` for an undefined technique, `CapabilityUnsupported` outside
  the allowed set, `InvalidState` with a custom `IRenderFeature`) and crosses the ordered asset inbox
  (`EAssetInboxKind::TechniqueChange`). On the render thread `FRenderFrameLoop::SwitchTechnique`
  completes the in-flight frame (`CompleteInFlightFrame`, shared with `Resize`; a switch waits up to 15 s
  where a resize waits 1 s, since the first path tracing frame may sit in the driver compiling its programs), builds the new
  `FRenderPathTracingPass` from the settings in effect through `FRenderFrameResources::CreatePathTracingPassIfNeeded`
  *before* installing it (a failure keeps the previous technique and is drained as an
  `ERenderAssetKind::Technique` failure whose id is the requested technique) or resets the pass to
  fall back to the retained forward pass. The technique in effect is "path tracing exactly while its
  pass exists"; `FRenderFrameStatus::Technique` mirrors it (stamped at the head of every render
  command) and `bHasForwardPass` is false while path tracing runs. A fresh pass has no history and
  flattens the retained geometry on its first frame, so no explicit scene rebuild exists; requesting
  the technique already in effect changes nothing. The device,
  swapchain and extent are untouched. Coverage: `FTechniqueSwitch_Null.*` (Raster/PathTracing
  round trips, draw counts, sample reset, rejections, failure reporting) in
  `PathTracingPassTests.cpp` and `FTechniqueSwitch_OpenGL.*` (real pixels in both directions) in
  `PathTracingOpenGLTests.cpp`; the shared Source-format forward program is
  `Tests/Integration/Frame/ForwardTestShaders.hpp`.
- Materials are strict XOR: exactly one of `Shaders` or `Surface` (`FSurfaceDesc`,
  principled subset in `Frame/RenderAssetTypes.hpp`, no anisotropy without tangents). Under
  Raster a surface material is lit by the raster pass (below) and a shader material is drawn by
  the forward pass. Without a raster shader set, a surface material draws through the pinned
  session-default pipeline, its culling ignored. Validation takes the named `FRenderGeometrySpans`
  bundle (Colors/Normals share a type). The device registry keeps CPU copies of
  positions/normals/indices for PT flattening only when the session allows path tracing (pending CPU
  copies are released after upload).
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
  `Frame/RenderFrameContracts.hpp`: bytecode of the vertex, present and compute stages, the latter indexed by
  `EPathTracingKernel`, format, inline size ≥ 496 bytes, six scene-buffer slots); it never loads or compiles GLSL
  itself — ShaderCompiler's `FShaderProgramLoader::LoadPathTracingShaderSet` compiles the stages owned by the
  `Shaders` module (`Private/Lumen/PathTracing/` roots + `Public/Lumen/` libraries) from a declarative
  `FPathTracingProgramDesc` (directory scan, zero shader filenames in C++; a compute stage names its kernel with
  `#pragma lumen_kernel <Name>`) and `ValidatePathTracingShaderProgram` pins the contract against the same public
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
  **Slots.** A frame does not trace every pixel. `FTemporalAccumulationState::Plan` picks one of the
  `SlotCount` (4) slots, one pixel of every 2x2 block, in the order 0, 3, 1, 2, and `Commit` records it once
  submitted. The textures store the slots side by side rather than interleaved (`Storage/` in the shaders), so what a
  frame touches is contiguous. A *sample* is one path in every pixel, hence four frames: `TargetSamples` and the history
  limits below keep their meaning per pixel. Frame modes (`EPTFrameMode`), with their dispatches and draws, denoiser on:
  - `Full`: every slot at once (30; 31 for the first frame of a pass, which also bakes the cloud noise). First frame,
    after a discard, and every frame without `bAccumulate`.
  - `Settled`: view and light unchanged for the last four frames; trace, fine wavelet, coarse wavelets, present (7).
  - `Moving`: reproject, trace, coarse wavelets, compose, present (8). Slots follow the view one by one: each keeps the
    camera it was last reprojected to (`FPTSlotView`), and the frame in which it is due carries it to the current one.
  - `Idle`: the target is reached; the last image is drawn again (1).

  With `PathTracing.bInterleave` off, `Settled` and `Moving` do the work of the four slots in one frame
  (`FPTFramePlan::bEverySlot`): a sample is then one frame, which costs about as much as a `Full` one.

  **Kernels** (`PathTracingFrameRecorder` records them, `PathTracingPipelines` owns them, `PathTracingTargets` owns
  the textures and one binding set per combination a kernel needs):
  - `Reproject` (moving only) carries the history of the slot to the new camera. It is also where history is judged: taps
    are validated by normal, tangent-plane distance and point distance; a 3x3 search catches moving silhouettes; the long
    average is clamped to the mean ± 1.5σ of the pure short averages around it (history rectification) and restarts at
    4 samples when the clamp moved it noticeably; view-dependent surfaces (sharp metal, clear coat, refraction) keep a
    shorter history, and every surface keeps at most as many samples as fit in a view turn of half the GGX alpha of its
    sharpest lobe. After an environment change (`HistoryFlagLightingChanged`) sharp reflections keep at most 3 samples. The
    sky keeps none. A still scene is never clamped, so it converges unbiased. What is averaged is *lighting* (radiance over
    the demodulation albedo), never radiance: the albedo changes with the angle of the view.
  - `Trace` traces the paths of the slot and adds them to the history: 16 bytes per pixel (`HistoryRecord`: long average
    with its count, short average over at most 4 samples, deviation, purity) and 4 bytes of surface
    (`SurfaceGuide`: octahedral normal and distance). The first vertex that samples the emitters resamples `Light.Candidates`
    points down to one shadow ray; both MIS weights account for it (`EmitterCandidateCount`). While the view moves, a sample
    is held within 8 times the lighting expected there: a still view averages such a path away, a moving one shows a dot.
  - `FineWavelet`, then `CoarseWavelet` for steps 2 to 16: edge-stopped à-trous passes on the demodulated lighting of the
    slot. `Denoise.PassCount` says how many coarse ones: they alternate between two textures and end in the image, hence an
    even number, and the kernel has no room for a step wider than 16, hence 4 at most.
  - `Compose` (moving and full) completes the image. **Every pixel finds the surface it shows with a primary ray of its
    own**, so geometry, silhouettes and albedo are exact at full resolution every frame; only the lighting of the
    three slots not traced this frame is reused, from the previous image, or from the pixels just traced where that one
    did not show the surface or shows it late (reflections, and anything behind glass). A pixel neither of them knows (a
    detail thinner than a block, the rim of a glass) copies its traced neighbour, albedo included: lighting alone, taken
    from another surface, gives a colour neither has. A pixel left almost black (`DarkestShownLighting`) by the one path
    that reached it counts as not known, traced or not, and copies the nearest lit one: it would show as a black dot. The sky, seen directly or in a mirror, is evaluated; in a mirror
    over a cone as wide as its gloss.
  - `Present` remodulates, exposes, applies ACES + sRGB and dithers in the target. While the view moves it blends the
    lighting of the 3x3 pixels that show the surface, which evens out the four slots.
  - `CloudNoise` bakes the ranks of the tileable cloud noise once, into a 512x512 texture of 8 bits kept across resizes.
    Reads of it are scattered: a 2048x2048 texture of 32 bits cost 1.6 ms more per image at 1080p on an integrated GPU, by
    missing the caches alone.
  **Moving view.** An image of a moving view shows one ray per pixel (`ShowsSingleRays` in the shaders), where a still one
  averages thousands. So all pixels share one jitter per image (outlines stay sharp instead of dotted), and a ray toward
  the sky averages the clouds over its whole pixel. Judge any change to these kernels on **fast** motion, on images of the
  real window: turning at 60 degrees per second hides ghosts, bands and holes that a flick of the mouse shows.
  `TemporalAccumulation` discards history only on
  scene (`FPTSceneChangeTracker` compares the mesh records and the transform each mesh addresses only:
  the camera actor's transform is in the snapshot too, and comparing it rebuilt the BVH and dropped
  the history on every frame of a camera move), projection, extent, integrator settings or sky-override changes; a camera move caps it
  at `History.CameraLimit` and an environment change at `History.LightingLimit`, both also
  bounded by half of `TargetSamples` so tracing always resumes after a change.
  The BVH reaches the GPU packed (`Bvh/PathTracingBvhPacker`): 64 bytes per inner node holding the bounds of both
  children, leaves folded into the child reference, so a visit reads one node instead of three.
  `Status.ExtensionFrameCount` mirrors the sample count; camera-basis and analytic-sky
  extraction are shared by every technique (`Private/Renderer/Lighting/`), and the packed scene is uploaded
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
  never carry transition arrays. An imported texture starts the next frame in the state its graph left it in: `Present`
  for the target when `SetTarget` came before its `Import`, `ShaderResource` otherwise.
- `Private/Renderer/Lighting/` is what every rendering technique derives from a frame before shading it.
  `CameraParams` picks the camera of a frame (`ResolveCamera`: the active one, else one at the origin that looks down -Z)
  and turns it into a position, a basis and a field of view (`ExtractCameraParams`) and a near distance
  (`ExtractNearPlane`). `EnvironmentParams` turns `FRenderEnvironment` into sun, sky and cloud values
  (`BuildEnvironmentParams`), and the image settings into what `Frame.Resolve` holds (`BuildResolveParams`: shaded extent,
  render scale, and the exposure, times the one estimated from the environment when asked). `ShadingParams.hpp` holds the C++ mirror of the GLSL types of
  `modules/Shaders.md` (camera, sun, sky, clouds, resolve, the 48 byte surface), with their offsets checked at compile
  time. A new technique uses these; it does not pack its own.
- `Execution/RenderPassTargets` holds the textures of the built-in passes. `FRenderPassTarget` is a texture, its view and
  the state it was left in; `MakeAttachmentDesc` describes a color or a depth attachment, with one or more samples; and
  `FRenderPassTransitions` groups the state changes one command needs into a single barrier. `RecordFullscreenDraw` draws the
  fullscreen triangle of an `FFullscreenDraw` (pipeline, textures, constants) into a rendering scope, and
  `RecordFrameTargetDraw` does it over the target of the frame, with its barriers. `SetClearedAttachment`
  (`Execution/RenderFrameInput.hpp`) fills an attachment that is cleared, then kept. Every pass uses these.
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
- Feature pipeline coverage: `Tests/Functional/Execution/RenderRHIConversionTests.cpp` (every public value, unknown ones
  refused, defaults), `RenderPassTargetsTests.cpp`, `Tests/Functional/Frame/RenderSceneDepthTests.cpp` (near plane at 1, far
  plane at 0), `Tests/Integration/Frame/FeaturePipelineTests.cpp` (pixels drawn through `FInstancedPassesFeature`: depth in
  any order, depth shared by passes, comparison sampler, culling, blending) and `ForwardOpenGLTests.cpp` (geometry just
  beyond the near plane). `PostFeatureHarness.hpp` returns the image a post feature draws in one call.
- **Scene session** (`Tests/Integration/Frame/OpenGLSceneSession.hpp`): every test and benchmark that draws a scene on the
  real device goes through it. Describe an `FScene` (objects with a mesh, a surface, a position, a yaw and a culling mode; a
  camera; an environment), then either call `RenderPathTracedScene( Scene, PathTracing )`, or open an `FSceneSession` with
  `MakeSessionDesc( Technique, Settings )`, move the camera or an object, `RenderFrames` or `RenderSamples`, and take the
  image with `Finish`. A step that fails throws with its reason. An object without a surface is drawn by the forward pass.
  `OpenGLSceneProbes.hpp` holds the meshes, the shader sets, compiled once per binary, and the pixel probes. Do not write
  another render loop in a test.
- **Technique parity** (`TechniqueParityOpenGLTests.cpp`, `FTechniqueParity_OpenGL`): the same floor, sphere, sun and sky in
  both techniques. The mean linear radiance of the sunlit floor must differ by less than 5 % (1.5 % when the test was
  written: 0.154 and 0.152). A change to a light, a lobe or the exposure that breaks it was made in one technique only.
  A second test compares, area by area, a wide ground crossed by the edge of a cloud shadow, at two heights: no area may
  differ by more than 10 % of the brightest one (4 % and 6 % when it was written).
- PT coverage: `Tests/Functional/Frame/PathTracingBvhTests.cpp` (builder vs brute force,
  filtering, capacity, mirror/skew normal transforms, exact normal-index mapping after dedup, packed nodes),
  `Tests/Functional/Frame/PathTracingSceneChangeTrackerTests.cpp` (transforms no mesh addresses, such
  as the camera's, never count as a scene change; mesh transform, flags, material and asset revision do),
  `Tests/Functional/Frame/PathTracingTemporalAccumulationTests.cpp` (slot rotation, lighting/camera caps, one
  reprojection per slot, discard, target, frames never submitted, what each setting restarts or keeps),
  `Tests/Functional/Execution/RenderSettingsTests.cpp` (bounds, refusals naming the setting and its range),
  `Tests/Integration/Frame/`
  `PathTracingPassTests.cpp` (Null: sample-count growth, capped history on environment and camera
  changes, per-frame draw count of the denoise chain, stabilization, settings and
  environment rejection, raster surface-material guard; `FRenderSettings_Null.*`: live changes, and a render scale the
  device refuses) and `PathTracingOpenGLTests.cpp`
  (headless 64x64 radiometry: sphere shadow, variance decay, variance under a moving camera, white furnace, analytic Lambert
  sun-only, specular sun disc, degenerate-triangle robustness; `FRenderSettings_OpenGL.*`: what the settings do to real
  pixels, light sampling included, which changes the noise and not the image; the real GLSL is compiled once
  per binary through ShaderCompiler's loader from the packaged `Lumen/` tree beside the test executable).
- **Null sessions** (`Tests/Integration/Frame/NullSceneProbes.hpp`): the tests that check what is recorded, and not its
  pixels, run on the Null device. `MakeNullDevice( bValidation )`, `MakeNullDesc( Stream, Side )` and `MakeNullShaders()`
  build the session; `RequestFrame`, `WaitForFrame`, `RenderFrame` and `WaitForStatus( Renderer, IsReached )` drive it, for
  a bounded time, and fail with the last status.
- **Frame benchmarks** (`Benchmarks/Frame/OpenGLFrameBenchmarks.cpp`): one scene (a floor and four spheres of metal, glass
  and light, under the default daylight) at 1280x720, in both techniques. A benchmark times a window of consecutive frames,
  32 for the path tracer and 256 for the raster, after a warm-up of a quarter of it: the completion of a frame is only
  published by the next one, so timing a single frame would bill two. Each run also logs the GPU time per frame, the video
  memory and the anti-aliasing applied. Measured on a Radeon 680M (OpenGL 4.6, Release, plugged in, 2026-12-25, median of
  5 samples):

  | Benchmark | Frame | GPU | Video memory |
  | --- | --- | --- | --- |
  | `FRaster_OpenGL.Render720pWithoutAntiAliasing` | 4.4 ms | 3.6 ms | 82 MiB |
  | `FRaster_OpenGL.Render720pFxaa` | 4.6 ms | 3.8 ms | 85 MiB |
  | `FRaster_OpenGL.Render720pTaa` | 4.8 ms | 4.0 ms | 99 MiB |
  | `FRaster_OpenGL.Render720pMsaa/2` | 4.9 ms | 4.0 ms | 103 MiB |
  | `FRaster_OpenGL.Render720pMsaa/4` | 5.4 ms | 4.5 ms | 124 MiB |
  | `FRaster_OpenGL.Render720pMsaa/8` | 6.3 ms | 5.4 ms | 166 MiB |
  | `FPathTracing_OpenGL.Render720p1SppDemoComplexity` | 24 ms | 22 ms | 85 MiB |

  - **MSAA 4x is the default**: it adds 0.9 ms of GPU time to an image without anti-aliasing; 8x adds 1.8 ms, and 42 MiB
    more than 4x.
  - The path tracer runs with 8 bounces and without accumulation, so every image is a `Full` one: four slots traced and
    denoised, several times the work of the `Moving` and `Settled` images a game shows. `RenderScale` and `MaxBounces` are
    the main budget settings.
  - Run `Build-Release/Source/Meson/Benchmarks/RendererBenchmarks.exe FRaster_OpenGL` alone, on a computer that is plugged
    in and idle. The shaders sit beside the executable, but its DLLs resolve through `PATH`: put
    `Build-Release/Source/Meson/Private/` first, or the libraries of the other build tree are measured in silence. To compare
    two versions, alternate two copies of the executable.
- `RHINullTestSupportSources` are linked only into tests/benchmarks; production
  Renderer code includes only `RHI/Public` from `Renderer/Private`.

## Notes for agents

- `-Werror` plus `-Wconversion`/`-Wsign-conversion`: map enums with explicit
  switches, never cross-family `static_cast`.
- Windowed OpenGL presentation is not available in headless CI (EGL
  surfaceless); use the headless/readback path for validation.

## Raster technique

`Frame/RenderFrameContracts.hpp` is the public contract of the raster programs: `ERenderRasterProgram`
(`CloudNoise`, `SkyIrradiance`, `Shadow`, `Surface`, `Sky`, `Display`, `ResolveSamples`, `Taa`, `Fxaa`, `EmitterLights`,
`Refraction`, `Transmission`, `CloudShadow`), `FRenderRasterShaderSet` (one `FRenderShaderSet` per
program, `IsComplete`) and `FRenderRasterShaderSet::ProgramContracts`, what each program must declare: exact size of
its `LumenRasterFrame` block, texture units and vertex attributes. The size is asserted against
`Raster::FRasterFrameParams` (`Frame/RenderFrameContracts.cpp`). A new program is a new enumerator, its contract and
its GLSL. The set is compiled by ShaderCompiler (`LoadRasterShaderSet`) and given to the session through
`FRendererDesc::RasterShaders`. A path tracing session takes it too: its `Fxaa` program serves both techniques.

`Private/Renderer/Raster/` owns the pass. `FRenderRasterPass` exists while the session allows raster and its set is
complete; `FRasterPipelines` builds one layout per program from the contract (FXAA excepted: its pass owns both), the
pipelines of the programs whose targets never change (cloud noise, sky irradiance, shadow, display, sample resolve,
TAA, emitter lights, cloud shadow) and the depth-only pipelines of the surfaces (the shadow program without its bias, one per culling mode).
`FScenePipelines` holds the three surface pipelines (cull none, front, back), the sky pipeline and the three glass
pipelines of each culling mode of one `FSceneLayout` (samples per pixel, velocity target or not). The pass lists the visible draws once per frame, then records:

1. the cloud noise, baked once per session;
2. the sky irradiance map (octahedral), baked once per environment generation from the same `SkyRadiance` the path
   tracer samples, so ambient light has no second sky model in C++;
3. the shadow of the clouds, baked while it follows a change of the environment (see [Cloud shadows](#cloud-shadows));
4. the lights of the emissive surfaces, baked when they differ from the ones held (see [Emitters](#emitters));
5. the sun shadow maps, one per cascade, from every visible proxy (shader materials included);
6. the opaque surface materials, then the sky where no surface is, then the glass surfaces, into an HDR target and a D32
   depth at the internal extent (`RenderScale`), multisampled under MSAA and with a velocity target under TAA. The sky is
   drawn in every raster session, also behind a scene of shader materials only (`TriangleGame`);
7. the samples resolved into that target (MSAA), or the image blended with its history (TAA);
8. the display program into the frame target, which also writes the depth at the output extent;
9. under MSAA or TAA, when a shader material is visible, the depth of the opaque surfaces again, at the output extent
   and unshifted (the depth of the display is the nearest sample, or jittered);
10. the forward pass, when a shader material exists: it loads that color and depth, draws only shader materials and is
   depth tested against the surfaces.

Every value reaches the programs through one inline constant block, written per draw (the `EmitterLights` bake puts
the light list in it, and the surfaces read the lights back from its texture), so raster keeps the GPU one frame ahead
without per frame buffers. `Lighting/SurfaceParams` (`PackSurface`) and `Lighting/EnvironmentParams`
(`BuildResolveParams`, `CloudNoiseSide`) are shared with the path tracer, as are `ComputeInternalExtent`,
`CreatePassSampler` (`Execution/RenderPassTargets`) and `ResolveVisibleTransform` (`Execution/RendererAssets`).

**Sun shadows** (`Raster/ShadowCascades`, `Raster/Lighting/SunShadow.glsl`). The maps are the layers of one `D32Float`
array of `Shadows.Cascades` layers (one texel when shadows are off). `BuildShadowCascades` splits the distance from the
near plane to `Shadows.Distance` (mostly logarithmic), covers the bounding sphere of each slice and snaps its center to
whole texels: turning the camera does not change the size of a cascade, and moving it does not make the edges crawl.
- The depth keeps the reversed convention: nearer the sun is larger, and the comparison sampler passes `GreaterEqual`.
- The shadow pipeline draws both sides without depth clipping, so a caster between the sun and a cascade is flattened
  onto its near side and still casts; a slope and constant depth bias and, in the shader, an offset along the normal
  keep surfaces from shadowing themselves.
- A surface reads the first cascade that holds it, filtered by 16 bilinear comparisons over a disc of `FilterRadius`
  texels, and fades out over the last tenth of `Distance`.
- Only the direct sun is occluded: sky light, sky reflections and emitters are not.
- A glass surface casts a full shadow, where the path tracer lets light through.

The cascade bounds reach the shaders in the inline block (`FShadowParams`, 96 bytes; the block takes the 512 bytes
available), and the matrix of the map being drawn takes the place of `ViewProjection`.

### Cloud shadows

The clouds also hide the sun. The `CloudShadow` program writes the share of the solar disc they hide at each place of the
ground (height 0) into a 512 by 512 `R16Float` texture: one period of the layer, 4000 m, repeated. A surface reads it where
the ray toward the sun that passes through it leaves the ground, so a shadow stands at the right place at any height below
the clouds. `Shadows.bEnabled` does not remove it: that setting is about the shadow maps.

The clouds are 2100 m above the ground by default: a sun moving fast (the arrows of the demo, 2 hours per second) sweeps
their shadow by tens to hundreds of metres per image, and a whole scene would go in and out of it every few images. The
shadow therefore follows the light over `Shadows.CloudHistory` images, as the path tracer does with `History.LightingLimit`:
- `Raster/CloudShadowHistory` gives each new shadow a weight of `1 / CloudHistory` over the one kept, by fixed function
  blending (`FCloudParams::ShadowWeight`), after every change of the environment generation.
- Once less than 1/256 of the past is left (175 images at 32), the exact shadow replaces it and the bakes stop: a still
  light costs nothing, and its image does not depend on the setting.
- The first image, and the first one after a technique switch, take the exact shadow. An image that is not submitted
  changes nothing (`Commit`).

The setting counts images, not seconds: at 120 images per second, 32 of them last half as long as at 60. After an
abrupt change (an hour set by a script), the shadow of the clouds has covered 95 % of the way after about 100 images at the
default, while the sun and the shadow maps change at once. The penumbra is the one of a surface on the ground, slightly
wide for one high above it.

### Glass

A surface for which `FSurfaceDesc::IsRefractive()` holds is drawn after the sky, tested against the depth of the opaque
surfaces and writing none. The draws are sorted from the farthest to the nearest by the view depth of the centre of
their mesh bounds (`FRenderGeometryAsset::Bounds`); equal depths keep the order of the proxies.
1. `Refraction`, for every glass: where no opaque surface is (its pixel stage writes the far plane), the sky is
   replaced by the sky seen along the refracted ray. The nearest glass wins.
2. Then for each glass, `Transmission` multiplies what lies behind by `BaseColor * ( 1 - Fresnel )` times the glass
   share of the surface, and the surface program, blended additively, adds its mirror reflection of the sky (sun disc
   and sun shadow included), its other lobes and its emission. It writes neither depth nor motion: TAA reprojects what
   is seen through the glass.

Limits: what is seen through glass is not deflected, except the sky; only the nearest glass bends it, once. Sorting is
per mesh, so meshes that cross each other are not ordered per pixel. Glass is not in the depth given to the forward pass
(a shader material behind it is drawn over it) and casts a full shadow. Any non-metal of non-zero `Transmission`
takes this path, even a mostly opaque one, and its own layers are not ordered: on a concave or self-overlapping mesh
they add up in triangle order.

### Emitters

Every visible `Surface` material that emits lights the other surfaces as a sphere light
(`Raster/EmitterLights`): centred on the bounds of its mesh, of radius half their largest side once transformed. The
`MaxEmitterLights` (16) of the greatest luminance times squared radius are kept, strongest first. They are written by
the `EmitterLights` program into a 16 by 2 `RGBA32Float` texture, only when the list changes, so no per frame buffer is
needed. A surface adds, for each, its BSDF toward the centre times the radiance times the projected solid angle, with
lobes at least as wide as the sphere (`Raster/Lighting/EmitterLights.glsl`). A hollow or concave emitter also lights
itself. They cast no shadow, and the shape of an
emitter is that of its sphere: a large flat one is only roughly lit from.

### Anti-aliasing

| Method | Raster | Path tracing |
| --- | --- | --- |
| `None` | raw edges | smoothed by the accumulation |
| `MSAA` | multisampled scene targets | not applied: nothing is rasterized |
| `FXAA` | filter after tone mapping | the same pass |
| `TAA` | jitter, velocity and history | not applied: the path tracer has its own history (`PathTracing.History`) |

The requested method is kept whatever draws the image. `FRenderFrameStatus::ActiveAntiAliasing` is the one applied to
the last recorded frame: `None` where the table says not applied, with a custom `IRenderFeature`, or without the raster
shader set.

- **MSAA**: the scene is drawn into `RGBA16Float` and `D32Float` targets of `Samples` samples, then a fullscreen program
  resolves them in the shader, each sample weighted by `1 / ( 1 + luminance )` so that a very bright one does not erase
  the steps of an edge. The nearest depth is kept. No RHI resolve command is involved.
- **FXAA** (`Execution/RenderFxaaPass`): the technique draws into an intermediate `RGBA8Unorm` target and the filter
  writes the frame target, before the post features: what they draw (the UI, the console) is never filtered.
- **TAA** (`Raster/TemporalState`): the projection is shifted inside the pixel along a Halton (2, 3) sequence of
  `Taa.JitterSamples` positions. Surfaces and sky write their motion into an `RG16Float` target, from the previous
  camera and the previous world transform of each proxy. The history (two `RGBA16Float` images written in turn) is read
  there, clamped to the variance box of the neighbours (`Taa.ClampSigma`) and blended by `Taa.Blend`. It restarts after
  a resize, a technique switch, a change of targets, or a camera jump (more than `Taa.CutDistance` or `Taa.CutAngle`
  in one frame).

Shader materials are drawn by the forward pass over the finished image: MSAA and TAA do not smooth them, FXAA does.
They are tested against the depth of the surfaces at the pixel centers, the same under every method.

Not drawn: reflections of the scene (a surface reflects the sky), deflection of the scene seen through glass.

Coverage: `FRasterPass_OpenGL.*` (`Tests/Integration/Frame/RasterOpenGLTests.cpp`: analytic Lambert, sky lighting,
mirror, occlusion in both draw orders, shader material over surfaces at two render scales, sky, resize, shadows with one
and four cascades, shadow settings changed live, shadow distance, a caster far toward the sun, glass tinting and bending the sky, two stacked glasses in both object
orders, glass behind an opaque surface, the floor lit less the farther from an emissive sphere, the cloud shadow gradual then
exact), `FEmitterLights.*`
(`Tests/Functional/Frame/EmitterLightsTests.cpp`: sphere from bounds, the strongest kept in order),
`FAntiAliasing_OpenGL.*` (same file: intermediate levels on an oblique edge for each method, 8 samples finer than 2, no
TAA trail behind a moving object, what is drawn over FXAA left as it is, methods changed live, path tracing applying FXAA
only, shader materials occluded at the same pixels under every method, the sky without a camera), `FFirstImage_Null.MoreSamplesThanTheDeviceHasAreRefusedNamingItsMaximum` and `FShadowCascades.*`
(`Tests/Functional/Frame/ShadowCascadesTests.cpp`: coverage of the view, texel snapping, size under rotation),
`FCloudShadowHistory.*` (`Tests/Functional/Frame/CloudShadowHistoryTests.cpp`: weights while the light changes, exact shadow
once it is still, images not submitted). The scenes
are drawn through the shared scene session (see [Tests and benchmarks](#tests-and-benchmarks)).
