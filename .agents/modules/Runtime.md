# Module: Runtime

- **Type:** shared library (`Source/Runtime/meson.build`).
- **Depends:** Core, Scene, Renderer, ShaderCompiler and AppCore. It has no Launch dependency;
  Launch parses and passes `FEngineConfig`, keeping the dependency graph
  `Launch -> Runtime` acyclic without translating configuration types.
- **Status:** built.
- **Role:** owns the engine runtime loop and native/domain providers. Services
  communicate through typed topics and requests on the game-thread bus.

## Public surface

- `Engine/EngineConfig.hpp` — the single global engine configuration. Launch
  produces this type directly and Runtime consumes the same object. Backend
  selection uses `ERendererBackend`, not a second string-based setting.
- `Engine/EngineRuntime.hpp` — `FEngineRuntime` composition root, `Start`,
  `Run`, `Stop`, `RequestExit`, `AddModule` (appends a client `FEngineModule`
  after the engine providers, before `Start`), bus access, `FEngineRunSummary`
  and the free `Run(FEngineConfig, const TDelegateCallback<FEngineRuntime &> &)`
  overload that invokes the configure callback (Launch passes its registered
  `GetGameBootstrap()` there) on the freshly built composition root before
  `Start`. Instances are
  single-run: restarting after `Stop` returns `InvalidState`. The loop
  publishes `Frame.Input`, `Frame.Update`, then `Frame.PreRender` once per
  frame. It honors `RenderingConfig.MaxFrameRate`, `RuntimeConfig.MaxFrames`,
  exit topics and OS signals; shutdown runs in reverse provider order. World
  fixed stepping remains inside `FWorld::TryTick`, not in a second Runtime
  scheduler.
- `Errors/RuntimeError.hpp` — structured Runtime lifecycle failures
  (`ERuntimeStage`, `ERuntimeErrorCode`, `FRuntimeError`, `TRuntimeResult`).
- `Errors/RuntimeErrorConversion.hpp` — exhaustive `ConvertError` overloads into `FRuntimeError`
  (`EBusError`, `EActorSpawnError`, `ESpatialRegistryError`, `EOrbitControllerError`, `EWorldIngressError`,
  `FRendererError`, `FShaderCompileError`;
  renderer messages moved, enum codes mapped with per-code messages), `FEngineModule::CallService`
  bus flattening (transport failures prefixed with the topic name) and `LUMEN_LOG_DISCARD` terminal
  logging for void handlers (enum errors logged by reflected name via `Meta::EnumName`).
- `Engine/EngineBus.hpp` — three explicit bus contracts: event topics (optional/latest
  retention), command topics (`TBusCommandTopic`, fire-and-forget `Send`, no retention,
  drops without a subscriber counted in `GetDroppedCommandCount` and terminally logged
  once per drop episode) and synchronous single-responder requests. Required-wiring
  validation also rejects payload mismatches and cross-contract name collisions;
  `Publish`/`Send` imply idempotent advertising at module level. Actor-event relays
  (`Relay`, Phase 4): a per-world bounded Core `TCache` of latest events keyed by
  `(slot, event)` with sticky activation at the world's first relay, coalescing of
  `Latest` topics per dispatch tick, full in-order publication for `None` topics,
  duplicate registration ignored, detach/world-retire purge via tombstones. The world
  provider calls `DispatchActorEvents` on the game thread after a successful tick and
  after the journal clear; a failed tick publishes nothing (absence of an event never
  proves non-emission — subscribe to `World.TickFailed` to distinguish). Synchronous
  requests carry an explicit `FBusRequestContext` (the issuing module's name, injected
  by `FEngineModule::Request`; empty for caller-less bus requests) threaded through the
  erased dispatch, never stored on the bus. All service
  topics live under `Lumen::Topics`.
- `Services/InputService.hpp` — neutral keyboard/mouse events plus named actions.
  `FInputMouseMove` carries absolute `X/Y` plus raw, unscaled `DeltaX/DeltaY` from the previous
  move published by the same provider (zero on the first move); the application provider owns
  the position history. `FInputAxis2DAction`/`FInputButtonAction` are data bindings: subscribing
  through `FEngineModule` registers owned, override-resolved copies with the Input provider
  (same name + different bindings = wiring error naming both modules) and materializes a
  `Latest` axis topic / press-only button topic. `Input.FocusChanged` follows the synthetic
  releases the application provider publishes on focus loss.
- `Services/OrbitService.hpp` — instanced engine orbit cameras: `Orbit.Create`
  (`FOrbitDesc` -> copyable `FOrbitHandle` lease, strong `FOrbitId` per instance) and the
  `Orbit.Reset` command targeted by weak `FOrbitRef` (stale refs are no-ops).
- `Services/WindowService.hpp` — retained `FNativeWindowHandles` and title
  command. The topic is optional for headless subscribers. `Topics::Window::Extent`
  (`FRenderExtent3D`, `Latest`) carries the drawable size by value for clients; both window
  providers build it through the shared `MakeWindowExtent` helper (2D, depth 1).
- `Services/WorldService.hpp` — move-only `FWorldOwner` controlling logical closure and copyable
  `FWorldHandle` leases retaining storage. `World.Create` returns the owner; the owner converts implicitly
  to a handle for descriptors. Owner reset/provider stop immediately gates control operations (`WorldClosed`)
  without destroying retained storage or joining world workers in a public handle. Empty handles report
  `InvalidHandle`; the last completed frame remains readable after closure. Owner and handle forward the legacy
  `Get`, `GetJournal`, bounded `Post` (now `const`) and `TrySpawnSpatialActor` adapters until Phase 10.
  `TActorRef<TActorType>` is the typed weak address (copied lease + generational id): `Post` journals a listed
  message for the next tick (success = journaled, never gameplay-accepted; a stale ref dead-letters at the
  tick), `Tell` logs transport rejections terminally, `IsValid()` reports transport validity only, and
  `GetWorldId()` returns the stable world identity (0 when invalid). `FEngineModule::Route` journals a
  command topic straight into a typed mailbox without pre-validation; `FEngineModule::Relay` bridges
  actor events to an event topic after the tick.
  `FWorldOwner::Spawn<T>(const FSpawnDesc & = {}, Args...)` is the descriptive typed spawn: descriptor
  validation, handle liveness and mesh capacity run before any mutation, the initial transform applies
  to spatial types, and a mesh attachment failure after the recipe rolls the spawn back through destroy
  (a refused rollback destroy is logged terminally). `FWorldOwner::AttachMesh`/`DetachMesh` bind authored
  mesh content on existing actors (replace-in-place; detach idempotent for a live actor). The world lease
  retains the attachment handles (`FMeshAttachment`, defined in `RendererService.hpp` beside the asset
  handles, like `FSpawnDesc`); the Scene world stores only POD ids. Handles are released on detach, on
  logical close, and by the provider tick-end purge once the actor no longer exists.
- `Services/RendererService.hpp` — copyable `FRenderSession` leases. Releasing a handle only decrements
  its atomic public-lease count; the last release requests provider closure and never joins on the caller.
  The provider drains at `Frame.PreRender`, before a subsequent `OpenSession`, and at provider stop; it alone
  joins the renderer before releasing the world lease. `FRenderSessionDesc::World` is a world handle by value.
  The service also publishes `FRenderFrameStatus`, resizes sessions and logs the first presented frame
  itself once per session. Session `Shaders` (the pinned fallback material until the descriptive-spawn
  phase) and proxy/asset capacities (defaults 256/64) forward to `FRendererDesc`.
  Renderer assets are session-independent: `Renderer.CreateGeometry`/`CreateMaterial` return copyable
  `FGeometryHandle`/`FMaterialHandle` leases over the provider CPU registry (monotonic `FRenderGeometryId`/
  `FRenderMaterialId`, copied payloads, last release retires, provider drains at pre-render/open/close;
  no public unregister). Materials resolve `Shader.Load` eagerly in the caller's scope (`ERendererError::
  ShaderFailed` on failure, no identifier consumed). Live assets replay at `OpenSession` (capacity
  overflow fails naming the asset identifier, registry retained for retry); after open, creation/release
  queue as ordered renderer commands and dynamic failures publish on `Renderer.AssetFailed`.
- `Services/ShaderService.hpp` — shader program manifests (`FShaderManifest`/
  `FShaderManifestEntry`: owner module plus logical name and module-scoped relative
  `.vert`/`.frag` files) and the `Shader.Load` request topic. The provider scopes a
  logical name by the caller's module (`Triangle` → `TriangleGame/Triangle`); a name
  containing `/` is taken as fully qualified, and a caller-less unqualified name is
  rejected precisely. The bootstrap registry (`RegisterShaderManifest` /
  `GetShaderManifests` / `ClearShaderManifests` plus the generated-TU registrar
  `FShaderManifestRegistrar`) is drained atomically by `FEngineRuntime::Start`
  (a rejected batch registers nothing, leaves the registry intact and stops the
  Runtime); `FEngineRuntime::RegisterShaderManifest` forwards one manifest explicitly.
- `Services/NativeWindowEventsService.hpp` — native creation requests carry
  `FGenericWindowDescription` directly; resize events carry the window pointer.

## Private providers

- `FEngineApplicationModule` owns the platform application and one native
  message handler. It pumps on `Frame.Input`, publishes input/resize/exit and
  creates native windows directly from their AppCore description. Its handler tracks held
  keys/buttons; on focus loss it publishes synthetic releases in press order, clears the
  sets, re-baselines mouse position, then publishes `Input.FocusChanged`.
- `FEngineInputModule` (always populated) owns the action registry: per-module refcounted
  registrations released on module stop, config overrides by name (`FInputConfig` vectors),
  repeats filtered, opposites cancelling, no diagonal normalization, button press edges.
  It starts before client modules and stops after them in the stock composition.
- `FEngineWindowModule` owns the native window, publishes its shared native
  handles, applies titles and unsubscribes before native destruction.
- `FEngineWorldModule` calls `FWorld::TryTick` once per active world in creation order,
  stores the resulting frame index and clears ingress only after success, then dispatches
  that world's drained actor events to relays (journal clear strictly first, so commands
  sent back by relay handlers journal for frame N+1). It registers the per-world event
  cache at `World.Create` (capacity `clamp(MaxActors, 64, 4096)`) and unregisters it plus
  purges the world's relays when the world retires or the provider stops. Closed worlds
  are skipped and retired; a failed tick publishes `World.TickFailed`, logs once per distinct
  error, then applies the world's `ETickFailurePolicy` (default `RequestExit` sends
  `Engine.ExitRequested`; `Continue` keeps ticking). `World.Create` validates the descriptor
  (`FWorldDesc::Validate`) before any storage exists.
  storage with external leases drains on a later update once the provider holds the last reference, so worker
  shutdown normally stays on the game thread. Provider stop closes every lease and clears both lists. If an
  external lease outlives the provider itself, its final release necessarily destroys storage on the releasing
  thread because no provider drain remains. `FWorld` lives directly in its shared lease.
- `FEngineShaderModule` owns the unique `FShaderProgramLoader`: search roots default to
  the executable resource directory (never the working directory), the packaged
  `Forward.glsl` beside the executable is registered once at Start as the
  `Lumen/Forward.glsl` virtual include (missing header fails Start), manifests are
  validated transactionally (plain identifier names, relative `.vert`/`.frag` files,
  no duplicate scoped programs), and loads are forward-interface validated and
  idempotent (a registered set is returned shared). Its config is injectable for tests
  (filesystem, roots, header text).
- `FEngineOrbitModule` owns every orbit instance controller: optional
  `Input.*`/`FocusChanged`/`Window.Extent` subscriptions, drag deltas scaled consumer-side by
  `FInputConfig::MouseSensitivity` (wheel steps stay unscaled), aspect seeded from the latest
  extent (1:1 before the first) and committed per instance only after a successful resize
  journal append. Drag/wheel/extent broadcast to instances with live worlds; a press taken
  with no live instance never latches drag. Released instances drain at handler heads (camera
  destroyed while its world lives via `FOrbitController::Shutdown`).
- `FEngineRendererModule` owns one active render session. It forwards shared
  native handles and the configured backend directly to `FRendererDesc`, retries pending render/resize requests
  on `QueueFull` and publishes promoted status. Closure is drained at the head of `Frame.PreRender`, before
  `OpenSession` when a close is pending, and at provider stop. These provider paths alone call
  `RequestStop()`/`Join()` before releasing the world lease; public session destructors never do. A join longer
  than 100 ms emits a warning. `FRenderer` lives directly in the shared session state.

- `Internal::FEngineRuntimeLoop` owns the ordered frame publication, fixed-step
  alpha accumulation, frame-rate pacing and OS exit-signal polling. `FEngineRuntime`
  remains the composition root: it creates and starts the providers, then delegates
  the loop and finally stops providers in reverse order.

Provider base classes, concrete modules and lease/session state are private.
Launch and games consume service contracts, not these concrete types. RHI and
backend objects remain behind Renderer.

## Tests

- `Tests/Functional/Errors/RuntimeErrorConversionTests.cpp` — conversion exhaustiveness,
  `LUMEN_EXPECT` propagation into `FRuntimeError`, `CallService` success/inner/transport paths
  and discard descriptions.
- `Tests/Functional/Engine/EngineBusTests.cpp` — retention, required wiring,
  duplicate responders, request replies, void requests, unsubscribe and detach.
- `Tests/Functional/Engine/EngineRuntimeTests.cpp` — headless phase order,
  `MaxFrames`, exit-topic termination and clean shutdown with external world/session leases.
- `Tests/Functional/World/WorldServiceTests.cpp` — stable world scheduling, journal clearing,
  owner/handle copy and destruction orders, closure errors, retained frame storage and provider-side drain.
- `Tests/Functional/Renderer/RendererServiceTests.cpp` — geometry/capacity plumbing, session copies,
  deferred closure on pre-render/reopen, worker release and world storage retained by a session.
- `Tests/Functional/Shader/ShaderServiceTests.cpp` — scoped loads (caller, qualified, caller-less
  rejection, unknown scoped key), idempotent reload, transactional manifest validation, missing
  header at Start, registry take/drain accounting and `FEngineRuntime` forwarding.
- `Tests/Functional/Orbit/OrbitServiceTests.cpp` — orbit provider: sensitivity scaling (bitwise
  equivalence), drag gating incl. focus interruption, unscaled wheel, extent resize/guard,
  pre-create extent seeding, retryable creation, multiple instances (broadcast, targeted
  reset, release drain) and owner-closure forwarding gates.
- `Tests/Functional/Input/InputServiceTests.cpp` — action registry: axis math (opposites,
  diagonal, repeats), button edges, collisions naming both modules, shared actions, config
  overrides, unregister-on-stop lifetime, headless neutral axis, focus-loss zeroing.
- `Tests/Functional/Engine/EngineApplicationModuleTests.cpp` — provider mouse history: first move
  reports a zero delta, subsequent moves report raw per-move deltas; focus-loss synthetic
  releases in press order and idempotent physical releases.
