# Module: Runtime

- **Type:** shared library (`Source/Runtime/meson.build`).
- **Depends:** Core, Scene, Renderer, ShaderCompiler and AppCore. It has no Launch dependency;
  Launch parses and passes `FEngineConfig`, keeping the dependency graph
  `Launch -> Runtime` acyclic without translating configuration types.
- **Status:** built.
- **Role:** owns the engine runtime loop and native/domain providers. Services
  communicate through typed topics and requests on the game-thread bus.

## Public surface

- `Engine/EngineConfig.hpp`: the single global engine configuration. Launch
  produces this type directly and Runtime consumes the same object. Backend
  selection uses `ERendererBackend`, not a second string-based setting.
- `Engine/EngineRuntime.hpp`: `FEngineRuntime` composition root, `Start`,
  `Run`, `Stop`, `RequestExit`, `AddModule` (appends a client `FEngineModule`
  after the engine providers, before `Start`), bus access, `FEngineRunSummary`
  and the free `Run(FEngineConfig, const TDelegateCallback<FEngineRuntime &> &)`
  overload that invokes the configure callback (Launch passes its registered
  `GetGameBootstrap()` there) on the freshly built composition root before
  `Start`. `AttachModule`/`DetachModule`
  change the composition while running (below). Instances are
  single-run: restarting after `Stop` returns `InvalidState`. The loop
  publishes `Frame.Input`, `Frame.Update`, then `Frame.PreRender` once per
  frame. It honors `RenderingConfig.MaxFrameRate`, `RuntimeConfig.MaxFrames`,
  exit topics and OS signals; shutdown runs in reverse provider order. World
  fixed stepping remains inside `FWorld::Tick`, not in a second Runtime
  scheduler. The rate of this loop is not the rate of the screen: the renderer module asks for a frame only once the
  render thread took the one before the last, and logs what was shown when the session closes
  (`Render session finished: presented=…, presented/s=…`). Judge performance on that line, not on
  `Runtime finished: … fps=`.
- `Services/EngineModuleService.hpp`: live composition. `Engine.AttachModule` (request,
  `FEngineModuleFactory`; success means queued), `Engine.DetachModule` (command,
  `FEngineModuleRef`) and the `Engine.ModuleAttached`/`ModuleDetached`/`ModuleAttachFailed`
  events. Operations are applied in request order at the frame boundary, before `Frame.Input`,
  where nothing is being dispatched. An attached module starts after every provider and stops
  before them; a failed start, or required wiring of its own left unmet
  (`FEngineBus::Validate( Owner )`), destroys it and leaves nothing on the bus. Names must be
  unique (`Runtime` is reserved) and only attached modules can be detached: providers and
  `AddModule` clients are refused with a warning. Detaching a publisher does not revoke its
  retained values.
- `Engine/EnginePlugin.hpp`: opt-in engine modules. `LUMEN_REGISTER_ENGINE_PLUGIN( TModule )`, once
  in a `.cpp` of a Meson module of `Type` `'Plugin'`, registers a `FEnginePluginDesc` named after that
  module (`TModule( Bus )` or `TModule( Bus, Config )`); games select plugins with their Meson
  `Plugins` list, which links them whole. `FEngineRuntime::Start` composes the registry between the
  engine providers and the client modules, in dependency order (`Depends` between plugins) then by
  name. A duplicate or taken name, a missing dependency or a cycle fails `Start`; a factory returning
  null leaves its plugin out. Configuration lives in `FEngineConfig::PluginConfigs`, kept as parsed
  (`[PluginConfigs.<Plugin>]` or `--PluginConfigs.<Plugin>.<Field>=`) and read by the plugin with
  `ReadPluginConfig( Config, Name, Section )`: unknown keys inside a section are errors, a section
  naming no linked plugin is only warned about. A module holds its settings in a `TPluginSettings<TSection>`,
  which reads them at construction; `OnStartImpl` begins with `LUMEN_TRY( Settings.GetStatus() )`.
- `Services/ConsoleService.hpp`: the developer console contract only (`Execute`, `Complete`, `History`,
  `Output`, `Clear`, `Toggle`, `VisibilityChanged`, `PromptChanged`, `SetTheme`, `ThemeChanged`, and the
  public `EConsoleTheme`); the provider is the `DevConsole` plugin.
  `Execute` evaluates Lua through `Scripting.Execute`; no variable or command registry exists. `History`
  answers executed lines oldest first, `Complete` returns whole replacement lines and `PromptChanged`
  carries `lua>` or the attached mod's prompt. `Clear` is an ordinary scriptable command that a view consumes.
  `SetTheme` is a validating request returning the applied flavor (`Latte`, `Frappe`, `Macchiato`, `Mocha`)
  and publishing the retained `ThemeChanged` event the view follows.
- `Services/RuntimeService.hpp`: `Runtime.GetLoopSettings` and `SetLoopSettings`. Loop
  settings carry `MaxFrameRate` and `MaxFrameTime`; the setter validates both and returns the applied struct.
  These services need no console.
- `Services/DebugService.hpp`: what the engine measures of itself, as the reflected `FDebugStats`
  (`Frame`, `Load`, `Memory`, `Content`, `Health`, and `Custom` for modules). `Debug.GetStats` answers everything, `Debug.GetStat` one value by
  its dotted name (`"Frame.FrameRate"`; null when it has no value now, `UnknownName` when there is no such name),
  `Debug.FindStats` a flat table of the names matching wildcards. `Debug.Sampled` is published every
  `DebugConfig.SamplePeriod` (0.25 s). **Names are the fields**: adding a statistic is adding a `TOptional` field, there
  is no metric registry. **A value with no source is empty, never 0**: no frame rate headless, no average before the
  first period is over. `FrameRate` counts the images presented, `TickRate` the turns of the loop. `GpuPercent` is the
  part of the time of an image the GPU works on it, for this renderer only.
  `Load.Bottleneck` is the longest of the three works of an image (main thread, render thread, GPU) when it fills 85 % of
  the time of that image. When none does, it is `FrameCap` if `bVSync` or `MaxFrameRate` is on, else `Unknown`; it is also
  `Unknown` when one of the three was not measured. The GL thread that replays the commands is not measured.
  `Debug.DisplayInfo` validates a level (0 hides, up to `MaxDebugDisplayLevel`) and returns what is applied; the view
  of `DevConsole` follows the retained `Debug.DisplayChanged`. The start level is `DebugConfig.DisplayLevel`
  (`--DebugConfig.DisplayLevel=4`).
  - `Debug.SetStat` publishes a finite number of the calling module, or Null when it has none now. It is then read like
    any statistic, as `Custom.<Module>.<Name>`: `Custom.Mod.<Mod>.<Name>` for a mod. The name is one segment
    (`IsPlainName`), there are `MaxDebugCustomStats` of them for all modules, and a name can never hide the statistics of
    another module. They leave with their module: a mod has nothing to do, a C++ module goes through
    `RegisterWithProvider` with `Debug.UnregisterOwner`.
  - `Debug.StartCapture` records the statistics matching `Names` and returns the file, `<exe>/Captures/<Name>.json`. One
    capture at a time, `MaxDebugCaptureSeconds` and `MaxDebugCaptureSamples` at most. A script chooses a name, never a
    path. `Debug.CaptureFinished` follows every end: the time asked, `Debug.StopCapture`, or the engine stopping.
- `Errors/RuntimeError.hpp`: structured Runtime lifecycle failures
  (`ERuntimeStage`, `ERuntimeErrorCode`, `FRuntimeError`, `TRuntimeResult`).
- `Errors/RuntimeErrorConversion.hpp`: exhaustive `ConvertError` overloads into `FRuntimeError`
  (`EBusError`, `EActorSpawnError`, `ESpatialRegistryError`, `EOrbitControllerError`, `EWorldIngressError`,
  `FRendererError`, `FShaderCompileError`, `Script::FScriptError`, plus `FRuntimeError` back into
  `Script::FScriptError`;
  renderer messages moved, enum codes mapped with per-code messages), `FEngineModule::CallService`
  bus flattening (transport failures prefixed with the topic name) and `LUMEN_LOG_DISCARD` terminal
  logging for void handlers (enum errors logged by reflected name via `Meta::EnumName`).
- `Engine/EngineBus.hpp`: three explicit bus contracts: event topics (optional/latest
  retention), command topics (`TBusCommandTopic`, fire-and-forget `Send`, no retention,
  drops without a subscriber counted in `GetDroppedCommandCount` and terminally logged
  once per drop episode) and synchronous single-responder requests. Required-wiring
  validation also rejects payload mismatches and cross-contract name collisions
  (`Validate( Owner )` restricts it to one owner's declarations; detaching the owner that
  raised a mismatch lifts it, and a detached responder's topic is free for any owner);
  `Publish`/`Send` imply idempotent advertising at module level; `Withdraw` undoes it for its owner and forgets
  the retained value. Actor-event relays
  (`Relay`): a per-world bounded Core `TCache` of latest events keyed by
  `(slot, event)` with sticky activation at the world's first relay, coalescing of
  `Latest` topics per dispatch tick, full in-order publication for `None` topics,
  duplicate registration ignored, detach/world-retire purge via tombstones. The world
  provider calls `DispatchActorEvents` on the game thread after a successful tick and
  after the journal clear; a failed tick publishes nothing (absence of an event never
  proves non-emission: subscribe to `World.TickFailed` to distinguish). Synchronous
  requests carry an explicit `FBusRequestContext` (the issuing module's name, injected
  by `FEngineModule::Request`; empty for caller-less bus requests) threaded through the
  erased dispatch, never stored on the bus. All service
  topics live under `Lumen::Topics`; the contract vocabulary (keys, retention, need, errors,
  request context) is in `Engine/EngineBusTopics.hpp`. `GetStatistics` counts the live topics, their services
  (distinct name prefixes: `World`, `Renderer`...) and the dropped commands, with or without the script bridge.
- `Engine/BusScriptCodec.hpp`: the script bridge. The bus installs an `FBusScriptCodec` on a
  topic when its owner registers it (`Respond`; event `Advertise`/`Publish`; command `Advertise` or
  `Subscribe`) and its payloads are marshalable and default constructible: nothing is exposed by
  hand. `FindScriptTopic`/`ListScriptTopics` answer only for live topics (a responder, or a
  publisher/required owner), so a provider must **advertise** what it wants callable by name.
  `Request` and `Send` take a null payload as all defaults, turn a `TExpected` reply's error into
  `Script::FScriptError` and report a missing responder or a dropped command as `Unavailable`.
  `Subscribe` returns an `FScriptSubscription` (the callback may destroy it; a failing callback is
  logged once). Native-only payloads (pointers, factories) get no codec. Meson option
  `enable_script_bridge=false` installs none.
- Script objects, declared next to their types: every lease is one (`Geometry`, `Material`,
  `RenderSession`, `Orbit`, `Environment`; dropping the last value releases it). `World.Create`
  replies with a `World` that owns the world (`Spawn( Type[, Options] )`, `DestroyActor`, `AttachMesh`, `DetachMesh`,
  `Close`), `World.Find` with one that controls it as a guest (`Close` is `PermissionDenied`); a `FWorldHandle` field
  reads back from any `World`, a `FWorldControl` only from one that was created or found. `Actor.Post( Message, Payload )`
  takes the schema name of any listed message. A weak reference (`FOrbitRef`, `FEnvironmentRef`)
  reads from its lease object or its id: declare `TScriptRefTraits<TRef>` (`Services/ScriptRef.hpp`).
- `Actors/ActorTypeRegistrar.hpp`: `FActorTypeRegistrar{ GetProviderScope() }.Register<TActor[,
  TArguments]>( Name )` makes a type spawnable by name until the module stops. `TArguments` is a
  reflected aggregate the constructor receives, passed as the `Arguments` member of the spawn
  options. The world provider registers `StaticActor`.
- `Engine/Registry/OwnedRegistry.hpp`: `TOwnedRegistry<TEntry>`, the one way to hold entries
  on behalf of calling modules. Names compare case-insensitively and keep the first spelling;
  an entry is shared while the provider's predicate accepts it (else `FOwnedCollision` names
  the first registration and its oldest owner) and removed when its last owner releases.
  `BeginDispatch`/`ForEach` defer destruction, so callbacks may register or release.
- `FEngineModule::GetProviderScope()`: the extension point for service registrars.
  `FProviderScope::Register( …, Context )` is `RegisterWithProvider` plus ownership of the context the
  provider points to. A new service adds its own registrar class; it adds nothing to `FEngineModule`.
  `FProviderScope::Release( ReleaseTopic )` sends that release early: a provider registering with
  itself calls it from `OnStopImpl`, while it still listens, because the
  automatic release goes out after its subscriptions are gone and would be dropped. On the provider's side,
  `RequireServiceOwner( Context, Topic )` (`Services/ServiceOwner.hpp`) gives the owner to record, and refuses a
  request without a caller, which nobody could release.
- `FEngineModule::RegisterWithProvider( RequestTopic, Request, ReleaseTopic, Need )`: the one way
  to register state with a provider. The `FServiceOwnerRelease` topic is sent once per provider at
  stop or failed-start rollback, after the module's subscriptions are disconnected. Input actions
  and input capture go through it. `AdoptSubscription` tracks a subscription made outside the
  typed helpers.
- `Services/InputService.hpp`: neutral keyboard/mouse events plus named actions.
  `FInputMouseMove` carries absolute `X/Y` plus raw, unscaled `DeltaX/DeltaY` from the previous
  move published by the same provider (zero on the first move); the application provider owns
  the position history. `FInputAxis2DAction`/`FInputButtonAction` are data bindings: subscribing
  through `FEngineModule` registers owned, override-resolved copies with the Input provider
  (same name + different bindings = wiring error naming both modules) and materializes a
  `Latest` axis topic / press-only button topic, advertised while the action is registered (so scripts find it by
  name) and withdrawn with its last owner. `Input.FocusChanged` follows the synthetic
  releases the application provider publishes on focus loss. Key events carry `PhysicalKey`
  and `Modifiers` beside `Key`; `Input.Text` carries one typed code point.
  Capture: `Input.Capture` (holder = calling module, exclusive, errors name it),
  `Input.ReleaseCapture` (`FServiceOwnerRelease`, `Services/ServiceOwner.hpp`) and the retained
  `Input.CaptureChanged`. `FEngineModule::CaptureInput`/`ReleaseInputCapture` wrap them and
  stop/rollback release automatically. While captured, named actions are neutral and engine
  orbit ignores drag and wheel; a key held across either transition is inert until released.
  Raw key/mouse topics are **not** filtered: gameplay reading them honors `CaptureChanged`.
- `Services/OrbitService.hpp`: instanced engine orbit cameras: `Orbit.Create`
  (`FOrbitDesc` -> copyable `FOrbitHandle` lease, strong `FOrbitId` per instance) and the
  `Orbit.Reset` command targeted by weak `FOrbitRef` (stale refs are no-ops).
- `Services/EnvironmentService.hpp`: instanced per-world environments (orbit-shaped lease):
  `Environment.Create` (one live instance per world, `FEnvironmentDesc` with a single strong
  `HAL::FDuration` clock field) -> copyable `FEnvironmentHandle`; `Environment.Drive`/`Reset`
  commands targeted by weak `FEnvironmentRef` set held rates (state, not increments; the
  provider clamps to the public bounds and integrates them on `Frame.Update` together with the
  authored drift); `Environment.RenderStateChanged` (event, no retention) publishes the assembled
  `FRenderEnvironment` synchronously whenever clock, coverage or wind offset actually changes,
  with generations from one provider-wide monotonic counter. Sky cubemaps are rejected by name in
  MVP (the owned `FString` field is API-final for asset-root skies). On last lease release the
  provider publishes the renderer default daylight state for that world.
- `Services/WindowService.hpp`: retained `FNativeWindowHandles` and title
  command. The topic is optional for headless subscribers. `Topics::Window::Metrics`
  (`FGenericWindowMetrics`, `Latest`) carries logical size, physical drawable size and dynamic content scale.
  `Topics::Window::Extent` (`FRenderExtent3D`, `Latest`) remains the physical projection used by cameras and rendering;
  both providers build it through the shared `MakeWindowExtent` helper (2D, depth 1). Native metric changes arrive
  through `NativeWindow.MetricsChanged`; the legacy `Resized` notification remains available.
- `Services/WorldService.hpp`: three rights over a world. The move-only `FWorldOwner` closes it, the copyable
  `FWorldControl` changes it, the copyable `FWorldHandle` leases retain its storage, read it and post to it. `World.Create` returns the owner; the owner converts implicitly
  to a handle for descriptors. Owner reset/provider stop immediately gates control operations (`WorldClosed`)
  without destroying retained storage or joining world workers in a public handle. Empty handles report
  `InvalidHandle`; the last completed frame remains readable after closure. Both expose bounded `Post` and `GetWorldId`.
  World pointers and journal access are confined to the provider and private test hooks, not the public SDK.
  `TActorRef<TActorType>` is the typed weak address (copied lease + generational id): `Post` journals a listed
  message for the next tick (success = journaled, never gameplay-accepted; a stale ref dead-letters at the
  tick), `Tell` logs transport rejections terminally, `IsValid()` reports transport validity only, and
  `GetWorldId()` returns the stable world identity (0 when invalid). `FEngineModule::Route` journals a
  command topic straight into a typed mailbox without pre-validation; `FEngineModule::Relay` bridges
  actor events to an event topic after the tick.
  **Sharing:** `World.Share` (`FWorldShare{ Name, World }`, through `RegisterWithProvider` with
  `World.UnregisterOwner`) lets other modules and mods find a world by name; `World.Find` (`FWorldQuery`) answers an
  `FWorldControl` whose spawned actors belong to the calling module, its **guest**. `World.UnregisterOwner` takes back
  the shared names, the actor types and the guest actors of a module; a guest never closes the world.
  `World.GetStatistics` adds up the open worlds: worlds, actors, entities (actors with a position), attached meshes.
  `FWorldControl::Spawn<T>(const FSpawnDesc & = {}, Args...)`, which `FWorldOwner` forwards to like the other
  operations below, is the descriptive typed spawn: descriptor
  validation, handle liveness and mesh capacity run before any mutation, the initial transform applies
  to spatial types, and a mesh attachment failure after the recipe rolls the spawn back through destroy
  (a refused rollback destroy is logged terminally). `DestroyActor` removes an actor. `AttachMesh`/`DetachMesh` bind
  authored mesh content on existing actors (replace-in-place; detach idempotent for a live actor). The world lease
  retains the attachment handles (`FMeshAttachment` and `FSpawnDesc`, defined in `RendererAssetHandles.hpp`);
  the Scene world stores only POD ids. Handles are released on detach, on
  logical close, and by the provider tick-end purge once the actor no longer exists.
- `Services/RendererService.hpp`: copyable `FRenderSession` leases. Releasing a handle only decrements
  its atomic public-lease count; the last release requests provider closure and never joins on the caller.
  The provider drains at `Frame.PreRender`, before a subsequent `OpenSession`, and at provider stop; it alone
  joins the renderer before releasing the world lease. `FRenderSessionDesc::World` is a world handle by value.
  The service publishes `Renderer.FrameCompleted` with `FRenderFrameStatus`, resizes sessions and logs
  the first presented frame and first headless readback. A session descriptor contains only a world lease
  and an optional feature; proxy capacity derives from the world's mesh capacity, while asset capacity
  and readback policy come from `FRenderingConfig`. Shader sets belong to materials, not to the session;
  the first registered material initializes the forward pass when no explicit default was supplied.
  Frame diagnostics expose draw/proxy/mesh counts and warn on missing forward pipelines or rejected
  proxy episodes instead of silently presenting a blank scene. Materials are strict shader/surface
  XOR: `FMaterialDesc::Surface` carries a data-only `FSurfaceDesc` (no shader resolution, default
  raster pipeline fallback). `FRenderSessionDesc::Validate` rejects an undefined `ERenderTechnique`
  or out-of-range `Settings` before the renderer revalidates both at `Start`.
  Renderer assets are session-independent: `Renderer.CreateGeometry`/`CreateMaterial` return copyable
  `FGeometryHandle`/`FMaterialHandle` leases over the provider CPU registry (monotonic `FRenderGeometryId`/
  `FRenderMaterialId`, copied payloads, last release retires, provider drains at pre-render/open/close;
  no public unregister). `FGeometryDesc` carries optional `Normals` (empty = derived face normals in the
  PT pass; otherwise one finite non-degenerate normal per position, validated through the shared
  `FRenderGeometrySpans` core) copied into the lease state and replayed like positions/colors. Materials resolve `Shader.Load` eagerly in the caller's scope (`ERendererError::
  ShaderFailed` on failure, no identifier consumed). Live assets replay at `OpenSession` (capacity
  overflow fails naming the asset identifier, registry retained for retry); after open, creation/release
  queue as ordered renderer commands and dynamic failures publish on `Renderer.AssetFailed` (the log names the
  `ERenderAssetKind`; `Technique` and `Settings` failures of a live change travel the same channel).
  Live technique: `FRenderSessionDesc::AllowedTechniques` (`ERenderTechniqueMask`, default `None` = the starting
  technique only) is honored while `RenderingConfig.bAllowLiveTechniqueSwitch` is set (default true; off spares the
  CPU geometry copies path tracing needs). A mask containing path tracing makes `OpenSession` resolve the shader set
  (`ShaderFailed` by name without a provider), whatever the starting technique. Raster lights `Surface`
  materials with the engine raster set and draws `Shader` materials with their own shader set. `Renderer.SetTechnique`
  (request, `FRenderTechniqueRequest`: the technique alone) is validated synchronously by the provider
  and returns the accepted state or a structured refusal. `Renderer.GetTechnique` reads the latest published state.
  `Renderer.TechniqueChanged` (`Latest`, `FRenderTechniqueState`) carries the render thread's technique (a frame
  behind a request) and what the session allows, and is published on open, on change and with `bSessionOpen` false on
  close.
  Live settings: a session starts with `FRenderSessionDesc::Settings`, taken whole, or with `RenderingConfig.Settings`
  when it names none. The settings, their ranges and what each change costs are in `modules/Renderer.md`.
  `Renderer.GetSettings` returns those of the session, or the configured ones when none is open, as
  `FRenderSettingsState`: the settings plus `ActiveAntiAliasing`, the method applied to the last frame (the requested one
  stays in `AntiAliasing.Method`). `SetSettings` reads its patch against the same type and ignores
  `ActiveAntiAliasing`, so a whole reply can be given back. `Renderer.SetSettings`
  takes a `Parser::TPatch<FRenderSettings>`: only the fields it names change, over the last accepted settings, so
  successive requests add up. The reply is the whole result, or an `InvalidDesc` naming the field and its range, which
  changes nothing; from a script, an unknown field fails before the request is sent. `Renderer.SettingsChanged`
  (`Latest`, `FRenderSettings`) is published when a session opens, on each effective change, when the render thread could
  not apply a request and went back to the previous settings, and on close, with the configured ones. Settings last across
  technique switches; they are never written to the configuration.
  Post-features: `Renderer.AddPostFeature` (request, `FRenderPostFeatureDesc{Name, Order, Feature}`, native-only
  as the feature is a C++ object) returns a copyable `FRenderPostFeatureHandle` lease. The provider keeps one
  registration per lease (`FPostFeatureLeaseState`), replays the live ones into `FRendererDesc::PostFeatures` at
  every `OpenSession`, queues `RequestAddPostFeature` while a session is open and `RequestRemovePostFeature` when
  the last lease is released (retired on the next drain; a released name is free again). Empty name or null
  feature is `InvalidDesc`, a live duplicate name `InvalidState`; Initialize failures surface on
  `Renderer.AssetFailed`.
  `Renderer.CreatePrimitive` (`FPrimitiveDesc::Validate`, sizes finite and <= 1e6) generates
  centred plane/box/sphere/cylinder meshes with smoothed normals (private
  `EnginePrimitiveFactory`, CCW-outside winding) through the same lease path, memoized exactly
  (shape+size) up to a 256-entry provider cache (beyond it, fresh uncached leases).
  A `PathTracing` session open resolves the precompiled shader set from the shader provider
  (`ShaderFailed` by name when absent/unloadable); the environment provider's current state is
  pulled at open and its `RenderStateChanged` publications are forwarded live (both optional
  wirings: no provider composition keeps the renderer default daylight).
- `Services/ShaderService.hpp`: shader program manifests (`FShaderManifest`/
  `FShaderManifestEntry`: owner module plus logical name and module-scoped relative
  `.vert`/`.frag` files) and the `Shader.Load` request topic. The provider scopes a
  logical name by the caller's module (`Triangle` → `TriangleGame/Triangle`); a name
  containing `/` is taken as fully qualified, and a caller-less unqualified name is
  rejected precisely. The bootstrap registry (`RegisterShaderManifest` /
  `GetShaderManifests` / `ClearShaderManifests` plus the generated-TU registrar
  `FShaderManifestRegistrar`) is drained atomically by `FEngineRuntime::Start`
  (a rejected batch registers nothing, leaves the registry intact and stops the
  Runtime); `FEngineRuntime::RegisterShaderManifest` forwards one manifest explicitly.
- `Services/NativeWindowEventsService.hpp`: native creation requests carry
  `FGenericWindowDescription` directly; resize events carry the window pointer.

## Composition, channels and threading

- `FEngineModule` uses the build-provided module identity for its name and owned `Log` category.
  The name is owned by the module (`GetName()`), so it may come from a transient string; the bus
  keeps views of it until the module detaches.
  `OnStart`/`OnStop` are the lifecycle entry points; `OnStartImpl`/`OnStopImpl` are the overridable hooks.
  All bus handlers and service requests execute on the game thread. `CallService` is synchronous;
  `Send` delivers an intention without a reply; `Publish` broadcasts a fact or a chosen state projection.
- `TActorRef::Post` is the thread-safe, bounded exception for cross-thread producer calls. It journals
  a message for the next world tick; acceptance of that transport says nothing about gameplay acceptance.
  `Tell` adds terminal logging. `Spawn` and mesh attachment are control-thread operations, not arbitrary
  worker calls. Actor callbacks are confined per actor; their emissions reach bus subscribers only after
  the world tick and journal clear, on the game thread.
- Asset descriptors borrow their spans for one synchronous request and the provider copies them before
  returning. World, session, orbit, geometry and material handles are copyable leases, except the move-only
  world owner. Releasing a lease does not join a worker. Providers perform deferred destruction; only an
  external lease that outlives its provider necessarily releases its storage on the releasing thread.
- Games include `<Game/Game.hpp>` from Launch rather than depending on concrete providers, a shader loader,
  a filesystem or a rendering backend. The game target owns the executable, and its public static library
  remains consumable by tests and other modules.

## Private providers

- `FEngineApplicationModule` owns the platform application and one native
  message handler. It pumps on `Frame.Input`, publishes input/resize/exit and
  creates native windows directly from their AppCore description. It follows
  `Input.CaptureChanged`: text input is enabled only while captured, and Escape (press edge
  only) requests exit only while not captured. Its handler tracks held
  keys/buttons; on focus loss it publishes synthetic releases in press order, clears the
  sets, re-baselines mouse position, then publishes `Input.FocusChanged`.
- `FEngineInputModule` (always populated) owns the action registry (two `TOwnedRegistry`):
  actions shared per module and released on module stop, a case-only name variant refused
  (the name is also the bus topic), config overrides by name (`FInputConfig` vectors),
  repeats filtered, opposites cancelling, no diagonal normalization, button press edges,
  and capture arbitration.
  It starts before client modules and stops after them in the stock composition.
- `FEngineWindowModule` owns the native window, publishes its shared native
  handles, applies titles and unsubscribes before native destruction.
- `FEngineWorldModule` calls `FWorld::Tick` once per active world in creation order,
  stores the resulting frame index and clears ingress only after success, then dispatches
  that world's drained actor events to relays (journal clear strictly first, so commands
  sent back by relay handlers journal for frame N+1). It registers the per-world event
  cache at `World.Create` (capacity `clamp(MaxActors, 64, 4096)`) and unregisters it plus
  purges the world's relays when the world retires or the provider stops. Closed worlds
  are skipped and retired; a failed tick publishes `World.TickFailed`, logs once per distinct
  error, then applies the world's `ETickFailurePolicy` (default `RequestExit` sends
  `Engine.ExitRequested`; `Continue` keeps ticking). `World.Create` validates the descriptor
  (`FWorldDesc::Validate`) before any storage exists. Storage with external leases drains on a later update once the provider holds the last reference, so worker
  shutdown normally stays on the game thread. Provider stop closes every lease and clears both lists. If an
  external lease outlives the provider itself, its final release necessarily destroys storage on the releasing
  thread because no provider drain remains. `FWorld` lives directly in its shared lease.
- `FEngineShaderModule` owns the unique `FShaderProgramLoader`: search roots default to
  the executable resource directory (never the working directory). The provider knows
  no individual shader file — programs and their `#include`s resolve generically
  through the loader's search roots/environment (`modules/ShaderCompiler.md`), and
  missing files surface at Load. Manifests are validated transactionally (plain
  identifier names, relative `.vert`/`.frag` files, no duplicate scoped programs),
  and loads are forward-interface validated and idempotent (a registered set is
  returned shared). Its config is injectable for tests (filesystem, roots).
  `GetPathTracingShaderSet` exposes the loader's cached three-stage path tracing compilation
  (directory scan, no stage file known to the provider) for the renderer provider's PT opens.
  `GetRasterShaderSet` is the same for the raster programs. Every session asks for it at open when a shader provider is
  composed, whatever its techniques (FXAA uses it under path tracing too), and passes it as
  `FRendererDesc::RasterShaders`. Without a provider a session keeps the forward pass of its materials and applies no
  anti-aliasing. Both sets are compiled by the first session that needs them, then returned as they are.
  `Runtime::ResolveShaderProgramName` is the only place that scopes a logical name by its caller; `Shader.Load` and the
  materials both use it.
- `FEngineOrbitModule` owns every orbit instance controller: optional
  `Input.*`/`FocusChanged`/`Window.Extent` subscriptions, drag deltas scaled consumer-side by
  `FInputConfig::MouseSensitivity` (wheel steps stay unscaled), aspect seeded from the latest
  extent (1:1 before the first) and committed per instance only after a successful resize
  journal append. Drag/wheel/extent broadcast to instances with live worlds; a press taken
  with no live instance never latches drag. Released instances drain at handler heads (camera
  destroyed while its world lives via `FOrbitController::Shutdown`).
- `FEngineEnvironmentModule` owns every environment instance (`TMap<FEnvironmentId, Instance>`,
  drain at handler heads like Orbit). Creation validates the full descriptor and the one-live-
  per-world rule before mutation; generations come from one provider-wide monotonic counter and
  bump only on actual change. `Frame.Update` integrates authored drift + held Drive rates into
  the clock (`HAL::FDuration::FromSeconds`, saturating), clamps coverage, and wraps the wind
  offset by whole cloud tiles (`EnvironmentCloudWindWrapMetres`); publications are collected
  during integration and emitted after traversal (a handler answering with Drive drains
  reentrantly). Solar position/colour math is the pure private `EnvironmentMath` helper.
  `GetRenderEnvironment(worldId)` is the pull path the renderer provider uses at `OpenSession`.
- `FEngineRendererModule` owns one active render session. It forwards shared
  native handles and the configured backend directly to `FRendererDesc`, retries pending render/resize requests
  on `QueueFull` (the rejection warning is rate-limited to one per 5 s per request kind: at
  `MaxFrameRate=0` a per-tick or per-episode warning outruns the async logger worker and its unbounded
  queue drains only at shutdown) and publishes frame-completion events. Closure is drained at the head of `Frame.PreRender`, before
  `OpenSession` when a close is pending, and at provider stop. These provider paths alone call
  `RequestStop()`/`Join()` before releasing the world lease; public session destructors never do. A join longer
  than 100 ms emits a warning. `FRenderer` lives directly in the shared session state. It also
  retains the environment and shader providers (nullable ctor pointers, composed by
  `FEngineRuntime::PopulateModules`), and forwards live `RenderStateChanged` publications for the session's world to
  `RequestEnvironmentUpdate`. `OpenSession` works in two steps. First everything that can be refused without a session:
  the descriptor, the world lease, the capacities, then the shader sets (raster, and path tracing when the mask allows
  it), whose failure is a `ShaderFailed` that names the program. Then `StartSession`: replay of the live assets, pull of
  the environment, `FRenderer::Start`. Only this step holds a lease of the world, and any failure in it closes the
  session before the error is returned.

- `FEngineRendererModule` owns `Renderer.GetTechnique`, `SetTechnique`, `GetSettings` and `SetSettings` directly on its
  active session; the settings are read back from `FRenderer::GetSettings`, never kept a second time. With no session
  `GetTechnique` returns the default state and a write fails `NotRunning`; invalid techniques and settings return their `FRendererError` to native and script callers instead of only logging it.
- `FEngineRuntimeSettingsModule` provides `Runtime.GetLoopSettings` and `SetLoopSettings`.
  Settings are applied **to the configuration fields themselves** read by the loop; `MaxFrameTime` must stay
  positive and finite. `FEngineRuntime::ComposePlugins` inserts the module before client modules, but
  its services have no console dependency.
- `FEngineDebugModule` (module `Debug`, inserted right after it) takes one `FDebugSample` per period on `Frame.Update`:
  loop counters, `FEngineBus::GetStatistics`, `HAL::FPlatformResources::Sample`, `World.GetStatistics` and the last
  `Renderer.FrameCompleted`, forgotten when the session closes. Producers only add up; `Internal::MakeDebugStats`
  (`Private/Debug/DebugSampler`, pure) compares two samples. A counter that went back, as after a new render session,
  leaves its average empty. The module keeps the longest time between two images itself, over a period: a status only
  has the last two.
- `FRuntimeLoopCounters` (`FEngineRuntime`) is written by the loop and read by that module by reference. A tick is counted
  when the next one starts, with its real duration: `MaxFrameTime` caps the delta of `Frame.Update`, not the counters.
  `BusySeconds` excludes the wait of the frame limiter. The debug module takes `WorstTickSeconds` at each frame and
  puts it back to 0.
- **Readers.** An average covers the time between two samples **of the same reader** (`Internal::FDebugReader`: last
  sample, worst tick, worst image). The service is one, a running capture is another with its own period, so that a fine
  capture does not shorten the averages everyone else reads.
- `Internal::FDebugCustomStats` holds what `SetStat` publishes, in a `TOwnedRegistry`. `Internal::FDebugCapture` holds one
  capture without a clock: series, a Null for each sample without a value, and at the end the
  `Maths::ComputeSampleStatistics` of each series with numbers. It writes the file (`FDebugCaptureReport`) twice: empty at
  the start, so that a file nobody can write is refused at once, then complete. Samples stay in memory meanwhile.
- `Internal::FEngineRuntimeLoop` owns the ordered frame publication, fixed-step
  alpha accumulation, frame-rate pacing and OS exit-signal polling. It reads
  `RenderingConfig.MaxFrameRate` and `RuntimeConfig.MaxFrameTime` by reference every frame, so a live
  edit applies at once (`FFrameLimiter::SetMaxFrameRate` restarts the deadline when the cap changes). `FEngineRuntime`
  remains the composition root: it creates and starts the providers, then delegates
  the loop and finally stops providers in reverse order.

Provider base classes, concrete modules and lease/session state are private.
Launch and games consume service contracts, not these concrete types. RHI and
backend objects remain behind Renderer.

## Tests

- `Tests/Functional/Errors/RuntimeErrorConversionTests.cpp`: conversion exhaustiveness,
  `LUMEN_EXPECT` propagation into `FRuntimeError`, `CallService` success/inner/transport paths
  and discard descriptions.
- `Tests/Functional/Engine/EngineBusTests.cpp`: retention, required wiring,
  duplicate responders, request replies, void requests, unsubscribe and detach.
- `Tests/Functional/Engine/EngineRuntimeTests.cpp`: headless phase order,
  `MaxFrames`, exit-topic termination and clean shutdown with external world/session leases.
- `Tests/Functional/Engine/EngineRuntimeLoopTests.cpp`: loop counters: limiter wait not busy, blocked tick counted in full.
- `Tests/Functional/Debug/DebugSamplerTests.cpp`: exact statistics from two known samples, first sample, absent sources,
  counters that restart, frozen image, each outcome of the bottleneck and its threshold.
- `Tests/Functional/Debug/DebugServiceTests.cpp`: the `Debug` requests alone on a bus (known, absent and unknown names,
  wildcards, levels, retention, render session closing, worst image, live frame cap), numbers of a module until it leaves,
  captures (own end, second one refused, engine stopping, own pace), wrong configurations, and a blocked tick in a
  headless engine.
- `Tests/Functional/Debug/DebugCustomStatsTests.cpp`: accepted numbers and names, owners that cannot hide each other,
  release, full table.
- `Tests/Functional/Debug/DebugCaptureTests.cpp`: refused names, durations and periods; the file read back with its gaps
  and its summary; a file nobody can write.
- `Tests/Functional/World/WorldServiceTests.cpp`: stable world scheduling, journal clearing,
  owner/handle copy and destruction orders, closure errors, retained frame storage and provider-side drain; sharing
  by name, guests and the release of their actors.
- `Tests/Functional/World/StaticSpawnSnapshotTests.cpp`: descriptive spawn of `AStaticActor`
  with real geometry/material leases reaching the published snapshot (mesh record bound to the
  actor proxy, exact spawn transform) through the world/renderer/shader provider composition.
- `Tests/Functional/Renderer/RendererServiceTests.cpp`: geometry/capacity plumbing, session copies,
  deferred closure on pre-render/reopen, worker release and world storage retained by a session;
  primitives (shapes, memoization identity and cap, invalid-no-id), PT open failures by name
  (no/empty shader provider) and the environment pull+drive wiring smoke test.
- `Tests/Functional/Renderer/PrimitiveFactoryTests.cpp`: generated meshes — consistent spans,
  unit normals, CCW-outside winding on every triangle, radial sphere normals, flat cap normals.
- `Tests/Functional/Environment/EnvironmentServiceTests.cpp`: per-world uniqueness, descriptor
  validation consuming no identifier, cubemap rejection, held Drive integration across midnight,
  authored drift, rate clamping, Reset semantics, release publishing default daylight, stale-ref
  no-ops and wind-offset wrapping.
- `Tests/Functional/Environment/EnvironmentMathTests.cpp`: solar position conventions (equinox
  noon south, midnight below horizon and black, solstice ordering, southern-hemisphere inversion,
  sunrise east) and airmass reddening/intensity scaling.
- `Tests/Functional/Shader/ShaderServiceTests.cpp`: scoped loads (caller, qualified, caller-less
  rejection, unknown scoped key), idempotent reload, transactional manifest validation,
  start needs no shader file, registry take/drain accounting and `FEngineRuntime` forwarding.
- `Tests/Functional/Orbit/OrbitServiceTests.cpp`: orbit provider: sensitivity scaling (bitwise
  equivalence), drag gating incl. focus interruption, unscaled wheel, extent resize/guard,
  pre-create extent seeding, retryable creation, multiple instances (broadcast, targeted
  reset, release drain) and owner-closure forwarding gates.
- `Tests/Functional/Engine/EnginePluginTests.cpp`: start order and its refusals, composition
  between providers and client modules, declined factory, taken name, config sections and `TPluginSettings`. `DevConsole`, `UI` and `Scripting` are the in-tree
  users of the Meson `Plugin` type.
- `Tests/Functional/Engine/EngineFrameLimiterTests.cpp`: live cap change (budget, unchanged rate keeps the
  deadline, fresh deadline after an uncapped period, lower-bound timing of a 30 Hz cap).
- `Tests/Functional/Engine/EngineModuleAttachTests.cpp`: next-frame start, full removal and
  name reuse, taken names, provider detach refusal, isolated wiring failure, factory request,
  self-detach and scoped bus validation.
- `Tests/Functional/Renderer/RendererTechniqueTests.cpp`: the typed request service with no session and on
  the real headless provider: default and accepted states, refusals, announce on open, default allowed set,
  config switch off, `ShaderFailed` without provider, Raster to path tracing and back, close announcement.
  `RendererSettingsService`: configured or session settings, partial changes, refusals, announcements.
- `Tests/Functional/Renderer/RendererServiceProbes.hpp`: the headless configuration, world, triangle, session and frame
  pump of every test that uses the renderer services; `Tests/Functional/Shader/TriangleProgram.hpp`: the shader program
  they load from memory. Reuse both instead of writing another fixture.
- `Tests/Functional/Engine/ScriptBridgeTests.cpp`: the headless providers driven by name only:
  topic listing and schemas, request/send/subscribe, lease release, spawn and post by name.
- `Tests/Functional/Engine/OwnedRegistryTests.cpp`: sharing, collisions, casing, release
  during dispatch and reentrant registration from a walk.
- `Tests/Functional/Engine/EngineModuleRegistrationTests.cpp`: provider release once per topic
  on stop and failed start, optional degradation, adopted subscriptions, case-only action names.
- `Tests/Functional/Input/InputServiceTests.cpp`: action registry: axis math (opposites,
  diagonal, repeats), button edges, collisions naming both modules, shared actions, config
  overrides, unregister-on-stop lifetime, headless neutral axis, focus-loss zeroing.
- `Tests/Functional/Engine/EngineApplicationModuleTests.cpp`: provider mouse history: first move
  reports a zero delta, subsequent moves report raw per-move deltas; focus-loss synthetic
  releases in press order and idempotent physical releases.
