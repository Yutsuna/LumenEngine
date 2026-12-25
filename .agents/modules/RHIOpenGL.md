# Module: RHIOpenGL

- **Type:** Shared library (`Source/RHIOpenGL/meson.build`), depends on `Core`
  and `RHI` (Maths types are part of Core, not a separate module). Listed in
  the first `ModuleNames` list on every host OS (`Source/meson.build:13`),
  after `RHI` and before `Scene`/`Renderer`.
  The `gl`/`egl` pkg-config dependencies are opportunistic:
  GL entry points are resolved at runtime with `dlopen`/`eglGetProcAddress`,
  so a stale pkg-config environment does not break configuration. On Windows,
  `gdi32` and `user32` are added for WGL.
- **Status:** built.
- **Role:** OpenGL 4.6 core RHI backend. EGL surfaceless context on Linux/macOS
  (Mesa `llvmpipe` in CI), WGL context on Windows: both on one dedicated GL
  Executor thread; implements the `IRHIDevice` factories on top of it.

## Public surface (`Source/RHIOpenGL/Public/`)

- `RHIOpenGL/RHIOpenGLModule.hpp`: `CreateRHIOpenGLModule()`
  (`RHIOPENGL_EXPORT`).
- `RHIOpenGL/RHIOpenGLSurfaceBridge.hpp`: `CreateRHIOpenGLSurfaceBridge()`
  (`RHIOPENGL_EXPORT`) plus `FOpenGLNativeWindowDesc` and
  `EOpenGLNativeWindowSystem`. The factory accepts X11, Wayland and Win32
  native handles (Win32 needs no `NativeDisplay`). These are the module's two
  exported factory functions. Concrete backend classes live in `Private/`
  and are never exported; tests link them in through `GlobalTestModules`
  instead.

## Private layout (`Source/RHIOpenGL/Private/RHIOpenGL/`)

| Area | Responsibility |
| --- | --- |
| `Loader/` | Typed GL dispatch table, GL 4.6 constants, runtime symbol resolution |
| `Platform/Linux/`, `Platform/Windows/` | EGL surfaceless context (library/display handles cached for the process); WGL context and pixel-format setup |
| `Device/` | GL Executor and submission scheduler, capability/limit probe, device context, `IRHIDevice` factories |
| `Module/` | `IRHIModule`, adapter enumeration, device creation |
| `Types/` | Format, fixed-function state, error and object-identity mapping helpers |
| `Memory/` | Heaps, upload/readback allocators, transient allocator, native defragmenter |
| `Resources/` | Buffers, textures, texture views (a one layer texture read as an array gets a view of its own), samplers |
| `Bindings/` | Binding layouts, binding sets, descriptor allocator |
| `Shaders/`, `Pipelines/`, `Caches/` | GLSL 460 source shaders, pipeline layouts, DSA VAO cache, graphics/compute programs, LRU pipeline cache |
| `Commands/` | Command stream and opcodes, allocator, validated command list, FBO/state caches, `OpenGLCommandExecutor` orchestration and per-family `OpenGLCommandReplay*.cpp` opcode handlers |
| `Synchronization/`, `Queue/` | Timelines, semaphores, query pools, submission and condition-variable waits |
| `Presentation/` | Bounded swapchain ring and `IRHISurfaceBridge` present path |

Tests live in `Source/RHIOpenGL/Tests/` (backend-local suites plus the
conformance device factory). `Tests/Main.cpp` runs the standard pass with
validation off, then the conformance pass with validation on, and exits **84**
on failure.

## Notes for agents

- **GL-thread rule:** every native GL call, including `glDelete*` and sync
  object deletion, runs on the GL Executor. Destructors retire handles through
  `FOpenGLContext::DeferRelease`, whose callbacks are drained on the executor
  before shutdown; an invoked task fails fast if that executor has stopped. The
  only exception is capability probing, which creates and destroys its own
  temporary EGL context on the calling thread before any device exists.
- **Lock DAG:** `Queue::SubmitMutex` → device registry → context
  `SchedulerMutex` → semaphore mutex → task queue → debug-sink leaf → the
  rank-7 wait-state leaf (mutex + condition variable, no lock taken under it).
  Never call `InvokeOnGLThread`/`ExecuteOnGLThread` while a ranked lock is
  held, and release `SchedulerMutex` before polling GL or signalling semaphores.
- **Executor wake cadence:** the worker's wait predicate covers tasks, stop, and pending
  submissions (lock-free `PendingSubmissionCount` mirror — never lock `SchedulerMutex` under
  the task-queue mutex). While fences are active the wait drops to a poll (with yields) so
  completion is detected on the next scheduler pass instead of the next 10 ms timeout, which
  the Windows timer tick quantizes to ~15 ms of pure wake latency per frame.
- **Benchmark asserts:** never put a side-effect call inside `LUMEN_ASSERT`: under `NDEBUG`
  the macro compiles its condition away unevaluated (`CoreDefinitions.hpp`), which silently
  turned `EmptySubmitWaitLatency` into a 500 ms timeout measurement that never submitted.
  Hoist the call into a variable (as `BurstDrain` does) and fail the benchmark by throwing
  `std::runtime_error` on timeout (the runner records it as the failure); a log warning alone
  reports as passed. Sequential submit→signal latency measured after the fix: ~125–165 µs/pair.
- **Known intermittent teardown crash (unresolved):** repeated `RHIOpenGLBenchmarks` runs
  crash ~1/15 at HEAD with an access violation in the GL Worker thread inside
  `RHI::FRHIDeferredReleaseQueue::Drain` → `EnterCriticalSection` (write to `0x24`, captured
  via vectored-handler probe; `Drain` entered with a valid `this`). The rate amplified to
  5/10 with a `QueryPollScratch` member added to `FOpenGLContext` (poll-scratch swap), so that
  change was reverted pending root-cause. Suspect a context-teardown race corrupting the
  queue's `CRITICAL_SECTION`; treat any layout change to `FOpenGLContext` as crash-rate
  sensitive until this is understood.
- **Benchmark coverage:** `Benchmarks/` measures the raw executor (`Device/`: empty submit/burst),
  the real queue path (`Queue/`: sequential record+submit+wait, burst, validation off/on pair —
  decorator cost on the submit path measured within noise, <2%) and the draw path (`Commands/`:
  recording-only vs record+submit+wait per draw; marginal recording ≈0.8–1.3 µs/draw, sequential
  queue latency ≈135–142 µs vs ≈97–119 µs raw executor). Use `RecordSubmitWaitDraws` before/after
  for replay-cost changes (e.g. the per-opcode `glGetError` in the replay executor).
- **Submission batching:** all submissions replayed by one scheduler pass share a single GL fence
  (created after the last replay; only the segment's first `ActiveFences` entry owns the sync, the
  poll scan inherits its status for the `nullptr` followers, and `FailAllSubmissions` collects the
  sync exactly once from that owner). Interleaved before/after measurement (3 cycles, order-rotated
  variants): `BurstDrain/1000` 35.3 ms → 0.66 ms, `SubmitBurst/1000` 38.4 ms → 6.7 ms, sequential
  submit→wait unchanged (batch of one). The stable `Blocked` partition and stop-at-first-timeout
  fence scan measured neutral at n=1000 (the per-submission driver fence dominated) and remove the
  quadratic erase/poll-all worst cases. PathTracing gate re-verified after the change: ~17 ms/frame.
- **Header isolation:** do not include `<GL/gl.h>`, `<GL/glx.h>`, `<EGL/egl.h>`
  or `<X11/Xlib.h>` in general translation units: their macros (`None`, `Bool`,
  `Success`, `Always`, `Status`) collide with Lumen names. Keep vendor headers
  in one `Private/` translation unit and go through `Loader/` everywhere else.
- **Namespaces:** `.hpp` files use nested `namespace Lumen { namespace RHIOpenGL
  { … } }`; `.cpp` files qualify explicitly and put file-local helpers in an
  anonymous namespace; test files open `namespace Lumen { namespace { … } }`.
- **Pipeline state:** the `SetPipeline` payload carries the whole fixed-function state of a graphics pipeline as authored
  in the RHI: topology, rasterizer, depth-stencil, multisample and blend. The replay applies all of it through
  `FOpenGLStateCache`, defaults included, so nothing leaks from one pipeline to the next, and setting the same state again
  is free. A new field of an RHI state must be applied there too, never only when it differs from its default. Verified at
  pixel level by `OpenGLPipelineStateTests.cpp`, whose cases share one device on purpose, and by
  `OpenGLCullMode.AuthoredCullingChangesRasterization` in `OpenGLReadbackTests.cpp`.
  Native presentation explicitly selects `GL_BACK` before the swapchain blit.
- **Rasterizer:** points and lines are one pixel wide. The depth bias applies to every fill mode. `bDepthClip = false`
  clamps the depth instead (`GL_DEPTH_CLAMP`). `PatchList` is refused at creation (`Unsupported`): there is no
  tessellation stage.
- **Depth and stencil:** clip space is [0, 1] (`glClipControl`), and each face has its own stencil comparison and
  operations. `SetPipeline` resets the dynamic values: the depth bias to the one of the pipeline, the stencil reference to
  zero. Record `SetDepthBias` and `SetStencilReference` after it. The depth range of `SetViewport` ends with its
  rendering. GL applies the depth write mask to clears, so a load clear opens it and puts it back; a depth-only format is
  cleared with `glClearNamedFramebufferfv( GL_DEPTH )`, a combined one with `glClearNamedFramebufferfi`.
- **Multisampling:** a texture and a pipeline accept up to `MaxColorSamples` / `MaxDepthSamples`
  (`GL_MAX_COLOR_TEXTURE_SAMPLES`, `GL_MAX_DEPTH_TEXTURE_SAMPLES`). The RHI has no resolve command: resolve in a shader,
  with a `Texture` binding read as `sampler2DMS`.
- **Draws:** instance counts, first instance and vertex offset are honoured. `gl_InstanceID` starts at zero whatever the
  first instance: use an instance-rate attribute, or `gl_BaseInstance + gl_InstanceID`. Indirect draws and dispatches read
  `Count` records, `Stride` bytes apart, from `Offset`. Verified by `OpenGLDrawCommandTests.cpp`.
- **Recycled names:** GL gives the name of a deleted object to the next one created. A cache that compares names can then
  skip a binding that is needed. Objects are deleted between two streams, never during one, so each stream starts with
  `FOpenGLStateCache::ForgetBindings`, and `FOpenGLFramebufferCache` attaches its views again on every hit.
  `OpenGLStateCache.ARecycledTextureNameIsBoundAgain` covers it. Creating an object must not bind it: use the DSA calls.
- **Blend state:** the per-attachment blending and write mask of a graphics pipeline travel in the same
  `SetPipeline` payload and are applied by `FOpenGLStateCache::SetBlend` (`glEnablei`,
  `glBlendFuncSeparatei`, `glBlendEquationSeparatei`, `glColorMaski`). GL applies the write mask to
  clears too, so a load clear lifts it and puts it back. Verified at pixel level by `OpenGLBlendStateTests.cpp`.
  Test blending over a **non-black** target: over black, a blended and an opaque write give the same image.
- **Pixel tests** use `Tests/Functional/Commands/OpenGLRenderFixture.hpp`: device, shaders, targets, buffers, submission
  and readback. Row 0 of a readback is the lowest row in clip space.
- **Storage images:** a `StorageImage` binding is replayed with `glBindImageTexture`. As for the other classes, the
  GLSL `binding` is the rank of the entry among the storage images of its set, in slot order. Image units are state of
  the context for GL, but the AMD Windows driver loses them when the program changes or a barrier runs: the executor
  keeps the units it bound (`FReplayState::ImageUnits`) and binds them again before the first draw or dispatch that
  follows a `SetPipeline`, a `Transition` with a barrier or a `SetBindingSet`. Without it, the second kernel of a chain
  silently reads and writes nothing. `OpenGLStorageTexture.ImagesStayBoundAcrossPipelinesAndBarriers` fails if this is
  removed. An `UnorderedAccess -> UnorderedAccess` transition is the barrier between two dispatches that share an image.
- **Binding sets:** GL has one numbering of units per class for the whole pipeline layout, so a set starts where the
  previous ones end (`Base`). A `SetBindingSet` payload stores its handles from zero and carries both that base and the
  end of the whole layout: only units past the end are unbound, never those of another set.
  `OpenGLBindingSets.EverySetKeepsItsOwnUnits` fails if either is wrong.
- **Half floats** transfer as `GL_HALF_FLOAT`. As `GL_FLOAT`, a readback wrote four bytes per component into a buffer sized
  for two (`OpenGLHalfFloat.ReadsBackAsHalfFloats`).
- **Presentation thread** (`Presentation/OpenGLPresentThread`): a window whose bridge is the backend's own is shown from a
  thread and a context of its own, which share the textures and fences of the executor's. Swapping waits for the display:
  on the executor, that wait kept the next frame from reaching the GPU. `Present` posts the image with a fence, the
  thread waits on it *on the GPU* (`glWaitSync`), copies the image to the back buffer and swaps. An image is free again
  once its copy is over: `AcquireNextImage` waits for that when every image is queued, which paces the caller to the
  display. A failure is reported once, by the next call. Platforms opt in through `IOpenGLPlatformContext`
  (`CreatePresentContext`, `MakePresentContextCurrent`, `SwapPresentSurface`); only WGL does today, elsewhere the
  swapchain presents from the executor as before. Covered by `OpenGLPresentThreadTests.cpp`.
- **AMD Windows driver, waits:** `glClientWaitSync` with a timeout spins on a core, so fences are polled with a zero timeout
  and a sleep in between. `wglSwapIntervalEXT( -1 )` can block a swap for seconds.
- **Inline constants** are a uniform buffer of 512 bytes at most (`Device/OpenGLCapabilityProbe.cpp`). Its content is
  undefined until the first `SetInlineConstants`: a shader that reads constants nobody wrote sees what another device left
  in that memory, and may look right when run alone.
- **Video memory:** `FOpenGLDeviceContext::GetResourceBudget` counts what buffers, textures and heaps allocate, swapchain
  images included. A texture counts its texels (mips, layers, samples), not the padding of the driver; a *placed* texture
  counts too, because GL cannot place one in a heap and gives it its own storage. The total comes from
  `GL_NVX_gpu_memory_info` only, which the AMD Windows driver lacks: the total is empty there, because its
  `GL_ATI_meminfo` tells what is free, not the size.
- **AMD Windows GLSL compiler, known miscompile:** a value written inside a loop can be lost when the loop body also tests
  a condition that is constant for the caller. Seen in the BVH leaf loop: with the query kind tested per triangle, the
  closest hit distance came back unchanged. Write one function per case rather than a constant flag tested in the loop.
- **Honest capabilities:** advertise only what has been functionally verified:
  `AsyncCompute`, bindless resources, pipeline statistics, mesh/geometry/
  tessellation stages and Mailbox presentation are unsupported, and the only
  shader format is GLSL 460 source. Do not infer a capability from an extension
  string alone.
- **Dependencies:** no `AppCore`/SDL dependency; windowed surfaces come from
  `IRHISurfaceBridge`. Production `Renderer` links it privately via
  `PrivateDepends` (`Source/Renderer/meson.build:15`); clients must not
  declare or include it.
- **EGL process lifetime:** the EGL library handle and default display are
  cached for the process: repeated per-device `eglInitialize`/`eglTerminate`
  cycles exhaust Mesa's display slots in long conformance runs.
- **Backend limits at M7:** the device still creates a surfaceless EGL context,
  so `CreateRHIOpenGLSurfaceBridge` rejects coherent native-window handles with
  `Unsupported`. `FOpenGLSwapchain::Present` delegates to a caller bridge and
  has no blit into a window-visible framebuffer. Windowed OpenGL presentation
  therefore needs native-display device initialization before it can be
  claimed. Conformance covers headless draw/dispatch and Null-surface rings;
  the texture-to-buffer readback path is verified at pixel level by
  `Tests/Functional/Commands/OpenGLReadbackTests.cpp` (clear -> copy -> map round
  trip), which exposed and now locks a wrong `GL_PIXEL_PACK_BUFFER` constant
  (`0x88ED`, the *_BINDING query token, instead of `0x88EB`) in `Loader/GLSpec.hpp`:
  every readback copy failed with `GL_INVALID_ENUM` and returned zeros.
  Buffer/texture copies also set `GL_UNPACK_ALIGNMENT` / `GL_PACK_ALIGNMENT` to 1 around the transfer:
  the RHI packs rows tightly (`RowLength` pixels), and GL's default 4-byte alignment sheared 1, 2 and 3
  byte formats whose width is not a multiple of 4 (found by the `UI` overlay tests, which upload an R8
  atlas and read the drawn image back).
- **Build/verification:** reconfigure the trees with
  `Scripts/Windows/BuildMeson.ps1` / `Scripts/Linux/BuildMeson.bash` when
  adding a `.cpp`; every configured
  tree (`Build`, `Build-Release`, and `Build-TSAN` where TSan exists) must
  compile, `RHIOpenGLTests` must pass (TSan clean where TSan is built), and
  `python3 Scripts/CI/CheckClangFormat.py` must be clean. Mesa's per-draw
  driver allocations are covered by `lsan.supp`.
