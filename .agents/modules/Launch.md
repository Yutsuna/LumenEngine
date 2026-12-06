# Module: Launch

- **Type:** shared library (`Source/Launch/meson.build`).
- **Depends:** Core and Runtime. No direct AppCore, Scene, Renderer, RHI or
  backend dependency; those are reached only through Runtime's public facade.
- **Status:** built.
- **Role:** process entry-point and pre-launch layer. Launch initializes the
  logger, parses arguments directly into `Runtime::FEngineConfig`, reports
  diagnostics and transfers that same configuration to Runtime. It owns no
  alternate engine configuration and performs no field-by-field conversion.

## Public surface

- `Launch/LaunchEngineConfig.hpp` — `EngineConfigFromCommandLine` and
  `EngineConfigFromFile` return `Runtime::FEngineConfig`. Its rendering,
  window, input and runtime sections are reflected for parsing.
  `RuntimeConfig.bHeadless` disables native application/window providers and
  `RuntimeConfig.MaxFrames` provides a bounded run (`0` means until exit).
- `Launch/LaunchError.hpp` — `FLaunchError`, `ELaunchErrorCode` and
  `TLaunchResult`. Dynamic diagnostics own an `FString`; help maps to exit 0.

## Private surface

- `Launch/LaunchEngine.hpp/.cpp` — `GuardedMain` performs only pre-launch and
  moves the parsed `FEngineConfig` into `Runtime::Run`. It contains no frame
  loop, configuration translation or concrete provider.
- `Launch/LaunchEngineProcessGuard.hpp/.cpp` — RAII logger initialization and
  shutdown. OS exit signals are dispatched by Runtime on the game thread.
- `Main.cpp` — exported process entry-point for executables linking libLaunch;
  keep it minimal. `TestsExcludeFiles` excludes it from test objects.

## Tests

- `Tests/Functional/Launch/LaunchEngineConfigTests.cpp` covers defaults,
  nested command-line sections, headless/frame limits, help and owned parse
  diagnostics.
