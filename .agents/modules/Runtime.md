# Module: Runtime

- **Type:** shared library (`Source/Runtime/meson.build`).
- **Depends:** Core, Maths, Scene, Renderer, AppCore and Launch. This is the
  adapter/composition layer above the generic Launch kernel.
- **Role:** domain service contracts and their native providers. It keeps
  backend selection and all RHI objects inside Renderer/Private.

## Contracts

- `Services/InputService.hpp` — keyboard/mouse multicast subscriptions using
  neutral AppCore key and mouse values; no window resize or concrete handler.
- `Services/WindowService.hpp` — `Maths::FVec2i` extent, optional native handles,
  title and resize events. No shared `FGenericWindow` escapes the provider.
- `Services/WorldService.hpp` — `FWorldHandle` RAII, bounded ingress posting and
  stable world scheduling. Reset removes the world from ticking while a render
  session may retain the snapshot lease.
- `Services/RenderService.hpp` — move-only `FRenderSession`, readback policy,
  neutral extent/device text and game-thread status/resize events.

## Providers

- `FLaunchApplicationModule` owns the AppCore application and one native input
  handler. Escape/OS exit remains on the game loop; all other input is sent to
  subscriptions without linked decorator handlers.
- `FLaunchWindowModule` owns the native window and registers an internal
  `IWindowEventSink`; its RAII subscription is reset before window destruction.
- `FLaunchWorldModule` calls `FWorld::TryTick` once per world in creation order,
  then clears ingress after success even when no fixed step ran. Failed ticks do
  not clear the journal. No second fixed-tick loop is introduced.
- `FLaunchRendererModule` owns the `renderer` CLI option and allows one active
  render session at a time (a second `OpenSession` fails with
  `ERendererError::AlreadyRunning`). It retries pending render or resize
  requests on `QueueFull` and joins the worker synchronously during close.
  The `FRenderer` object is destroyed before releasing the world lease. A join
  longer than 100 ms emits a warning; there is deliberately no timeout.

Lumina consumes these interfaces only. It does not include concrete Runtime
providers and has no frame hook of its own.

## TestPlugin fixture

- `Source/TestPlugin/` is a separate shared library (`Depends: Core, Launch`)
  loaded by path in `LaunchTests`; no host statically links its implementation.
- `LumenGetPluginManifest()` exposes one `FPluginDescriptor` for
  `TestPluginModule` (id `0x4c756d656e546573`), whose `Create`/`Destroy`
  callbacks own the `TModule` instance. `-testpluginfail` forces a creation
  failure; `LumenTestSetAbiVersion` and `LumenTestGetLiveInstances` drive ABI
  and lifetime assertions.
