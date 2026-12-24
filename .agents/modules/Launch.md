# Module: Launch

- **Type:** shared library (`Source/Launch/meson.build`).
- **Depends:** Core and Runtime. No direct AppCore, Scene, Renderer, RHI or
  backend dependency; those are reached only through Runtime's public facade.
- **Status:** built.
- **Role:** process entry-point and pre-launch layer. Launch initializes the
  logger, parses arguments directly into `Runtime::FEngineConfig`, reports
  diagnostics and transfers that same configuration to Runtime together with
  the registered game bootstrap hook (`GetGameBootstrap()`), which Runtime
  invokes before `Start` so a game can append its modules to the composition
  root. It owns no alternate engine configuration and performs no
  field-by-field conversion.

## Public surface

- `Launch/LaunchEngineConfig.hpp`: `EngineConfigFromCommandLine` and
  `EngineConfigFromFile` return `Runtime::FEngineConfig`. Its rendering,
  window, input, runtime and debug sections are reflected for parsing.
  `RuntimeConfig.bHeadless` disables native application/window providers and
  `RuntimeConfig.MaxFrames` provides a bounded run (`0` means until exit).
- `Launch/LaunchError.hpp`: `FLaunchError`, `ELaunchErrorCode` and
  `TLaunchResult`. Dynamic diagnostics own an `FString`; help maps to exit 0.
- `Launch/LaunchGameBootstrap.hpp`: `FLaunchGameBootstrap`
  (`TDelegateCallback<Runtime::FEngineRuntime &>`), `RegisterGameBootstrap`
  (the last registration wins; an empty callback restores the engine-only
  composition) and `GetGameBootstrap`. `GuardedMain` passes the registered
  hook to the `Runtime::Run(FEngineConfig, InConfigure)` overload.
- `Launch/LaunchEngine.hpp`: public declaration of `GuardedMain` for the generated
  game entry point. It owns only pre-launch and the transfer to Runtime, not the frame loop.
- `Game/Game.hpp`: game SDK facade: typed actors, world and render leases, input actions,
  orbit service, module base and bootstrap registration. Engine modules continue to use
  precise includes. The game build definition supplies `LUMEN_MODULE_NAME`, consumed as the
  default module name of the `FEngineModule` constructor (expanded at the call site, in the
  calling module's translation unit) to name the module and its owned logger.

## Private surface

- `Launch/LaunchEngine.cpp`: `GuardedMain` implementation. It moves the parsed
  `FEngineConfig` and registered bootstrap into the configure overload of `Runtime::Run`,
  without translating configuration or instantiating a concrete provider.
- `Launch/LaunchGameBoostrap.cpp` (spelling as on disk): process-wide,
  function-local storage for the registered game bootstrap hook, so game-side
  static registrars do not depend on initialization order.
- `Launch/LaunchEngineProcessGuard.hpp/.cpp`: RAII logger initialization and
  shutdown. OS exit signals are dispatched by Runtime on the game thread.
- `Main.cpp`: exported process entry-point for executables linking libLaunch;
  keep it minimal. `TestsExcludeFiles` excludes it from test objects.

## Tests

- `Tests/Functional/Launch/LaunchEngineConfigTests.cpp` covers defaults,
  nested command-line sections, headless/frame limits, help and owned parse
  diagnostics.
