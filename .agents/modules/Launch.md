# Module: Launch

- **Type:** shared library (`Source/Launch/meson.build`), depends only on
  `Core` and `Maths`. No AppCore, Scene, Renderer, RHI or backend dependency.
- **Status:** built. Generic process kernel, module graph and plugin host.

## Public surface

- `Engine/` — process loop, immutable launch configuration, frame timing,
  `IEngineModule`/`TModule<T>` and static descriptors. `FDependencies` belongs
  to the completed derived module, never to the CRTP base; the helper is
  implemented in `Engine/Inline/LaunchEngineModule.inl`. Runtime engine
  modules register with `LUMEN_REGISTER_MODULE`; `FModuleManager` reconciles
  the registered descriptors.
- `Services/ServiceDependency.hpp` (+ `Services/Inline/ServiceDependency.inl`)
  — `TRequiredService`, `TOptionalService`, `TObservedService`, `TServiceSet`
  and `TServiceRef`. Domain interfaces live in Runtime, not here. Required
  access is guaranteed by topological lifetime; observed services expose no
  getter and use `OnBound`/`OnUnbound`.
- `Launch/ModuleManager.hpp` (+ `Launch/Inline/ModuleManager.inl`) — rooted
  desired state, exclusive/multiple slots, deterministic reconciliation,
  failure backoff, generation-based external references and deterministic DOT
  dumps. `Reconcile()` runs before input and fixed ticks. Requests made during
  callbacks apply at the next safe point.
- `Launch/LaunchModuleStack.hpp` — compatibility wrapper for static startup
  tests; new runtime composition uses `FModuleManager`.
- `Launch/LaunchError.hpp` — `FLaunchError` and `ELaunchErrorCode`; `ToExitCode()`
  maps each code to its stable numeric value (1–9).
- `CLI/` — command-line values; `renderer` is declared by Runtime's renderer
  provider and `moduledump` by the kernel configuration.
- `Plugins/` — versioned same-toolchain C ABI manifest, chunked stable string
  arena and `FPluginHost`. The host copies all descriptor strings/spans,
  unregisters descriptors and refuses to unload live modules.

## Tests

- `Tests/Functional/Engine/` — loop, config (+parser), timing, process-guard,
  engine-module and `TypedModuleTests.cpp` (CRTP descriptors) suites.
- `Tests/Functional/Launch/` — `LaunchModuleStackTests.cpp`, `LaunchErrorTests.cpp`
  and `ModuleManagerTests.cpp`.
- `Tests/Functional/CLI/CommandLineTests.cpp`.
- `Tests/Integration/Plugins/PluginHostTests.cpp` — loads `TestPlugin` by path
  with no static link to its implementation. `Launch` declares
  `TestBuildDepends : ['TestPlugin']` (`Source/Launch/meson.build:24`), so
  `meson test -C Build --suite Launch` builds the fixture before running.

## Lifecycle rules

- Construct first, bind required/passive services, call `Initialize`, then
  notify observed services and publish the new module. Partial failures remain
  valid RAII objects and receive no false `OnUnbound`.
- Before destroying a provider, unbind observed/passive/collection references
  of survivors while the provider is alive. Then destroy in reverse topological
  order. Required-provider swaps recreate dependents; state preservation is not
  implied.
- Plugin instances use their descriptor's `Destroy` callback. No tick thunk,
  instance, live external reference or pending retry may survive an unload.
- `FLaunchError` remains trivially copyable. Dynamic plugin errors and metadata
  are interned before being retained; no allocation occurs in process OOM paths.
- The plugin fixture is a separate shared library; `LaunchTests` loads it by
  path and has no static link to its implementation.

## Notes for agents

- Keep domain types in their own libraries. Runtime providers implement the
  domain-facing contracts; the kernel must not include their concrete headers.
- Initial root startup remains fail-fast. Runtime initialization failures use
  `Failed`/`Blocked` diagnostics and deterministic frame backoff.
- Keep `Main.cpp` minimal. Test/benchmark runners return **84** on failure;
  `LUMEN_EXIT_FAILURE` is also the `ValueOr` fallback in `GuardedMain`, while
  other process failures map through `FLaunchError::ToExitCode()` (1–9).
