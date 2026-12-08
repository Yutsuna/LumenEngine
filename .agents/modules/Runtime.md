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
- `Engine/EngineBus.hpp` — typed multicast topics, optional/latest retention,
  synchronous single-responder requests, required-wiring validation and RAII
  `FSubscription` lifetime. All service topics live under `Lumen::Topics`.
- `Services/InputService.hpp` — neutral keyboard/mouse events. `FInputMouseMove` carries absolute
  `X/Y` plus raw, unscaled `DeltaX/DeltaY` from the previous move published by the same provider
  (zero on the first move); the application provider owns the position history.
- `Services/OrbitService.hpp` — engine orbit camera requests: `Orbit.Initialize`
  (`FOrbitInitializeDesc`: handle borrowed synchronously, lease retained by the provider on success,
  exactly one attempt per run) and `Orbit.Reset` (typed empty payload).
- `Services/WindowService.hpp` — retained `FNativeWindowHandles` and title
  command. The topic is optional for headless subscribers. `Topics::Window::Extent`
  (`FRenderExtent3D`, `Latest`) carries the drawable size by value for clients; both window
  providers build it through the shared `MakeWindowExtent` helper (2D, depth 1).
- `Services/WorldService.hpp` — move-only `FWorldHandle`, bounded ingress
  posting, creation request and `EWorldTickError` events. The handle forwards
  `TrySpawnSpatialActor` (lease retained for the call; invalid handle = `WorldClosed`).
- `Services/RendererService.hpp` — move-only `FRenderSession`,
  `FRenderFrameStatus` events, session/`FRenderExtent3D` resize requests and the
  `Renderer.RegisterGeometry` request: geometry queued (copied, optional colors included)
  before `OpenSession` is registered on the renderer at open and rejected with
  `ERendererError::InvalidState` while a session is active. `FRenderSessionDesc` carries the
  session `Shaders` and proxy/asset capacities (defaults 256/64) forwarded to `FRendererDesc`.
- `Services/NativeWindowEventsService.hpp` — native creation requests carry
  `FGenericWindowDescription` directly; resize events carry the window pointer.

## Private providers

- `FEngineApplicationModule` owns the platform application and one native
  message handler. It pumps on `Frame.Input`, publishes input/resize/exit and
  creates native windows directly from their AppCore description.
- `FEngineWindowModule` owns the native window, publishes its shared native
  handles, applies titles and unsubscribes before native destruction.
- `FEngineWorldModule` calls `FWorld::TryTick` once per world in creation order,
  stores the resulting frame index and clears ingress only after success.
  Provider destruction invalidates handles while renderer leases may retain
  snapshot storage. `FWorld` lives directly in its shared lease.
- `FEngineOrbitModule` owns the orbit controller: optional `Input.*`/`Window.Extent` subscriptions,
  drag deltas scaled consumer-side by `FInputConfig::MouseSensitivity` (validated finite and
  non-negative at `Start`; wheel steps stay unscaled), aspect seeded from the latest extent (1:1
  before the first) and committed only after a successful resize journal append. It retains a copy
  of the world lease after a successful `Orbit.Initialize` and stops forwarding once the owner
  releases the handle (`Lease->Owner == nullptr`).
- `FEngineRendererModule` owns one active render session. It forwards shared
  native handles and the configured backend directly to `FRendererDesc`,
  retries pending render/resize requests on `QueueFull`, publishes promoted
  status and joins the render worker before releasing the world lease. A join
  longer than 100 ms emits a warning. `FRenderer` lives directly in the shared
  session state.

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
  `MaxFrames`, exit-topic termination and clean shutdown.
- `Tests/Functional/World/WorldServiceTests.cpp` — stable world scheduling,
  journal clearing and handle invalidation.
- `Tests/Functional/Orbit/OrbitServiceTests.cpp` — orbit provider: sensitivity scaling (bitwise
  equivalence), drag gating, unscaled wheel, extent resize/guard, pre-init extent seeding and
  input no-ops, reset-after-drag, initialize/reset rejections.
- `Tests/Functional/Engine/EngineApplicationModuleTests.cpp` — provider mouse history: first move
  reports a zero delta, subsequent moves report raw per-move deltas.
