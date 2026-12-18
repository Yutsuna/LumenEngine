# Module: AppCore

- **Type:** Shared library (`Source/AppCore/meson.build`), depends on `Core`
  only (Maths types are part of Core, not a separate module); external
  dependency `sdl3` (pkg-config, Linux only).
- **Status:** built.
- **Role:** application/platform layer: windows, application lifecycle,
  input, window events (SDL3-backed on Linux, Win32-backed on Windows).
  Renderer and its RHI backends are built separately and composed by
  `Runtime` above this layer; AppCore owns no rendering code.

## Public surface (`Source/AppCore/Public/`)

- `Generic/`: platform-independent API: `AppCoreError.hpp`
  (`EAppCoreError::Type`), `GenericApplication`,
  `GenericApplicationInput`, `GenericApplicationMessageHandler` (including
  `OnWindowFocusChanged(Window, bFocused)`; Windows maps `WA_INACTIVE`, Linux maps
  SDL focus gained/lost),
  `GenericWindow`, `GenericWindowDescription`. `FGenericWindowMetrics` separates the logical window size, the physical
  drawable size and the OS-provided `ContentScale`; `OnWindowMetricsChanged` reports changes of any of them.
  `GenericNativeWindowHandles.hpp` includes the shared Core contract in `HAL/NativeWindowHandles.hpp`, also used
  directly by Renderer; its width/height remain physical pixels. Generic `_DESCRIPTION`-style
  virtuals are placeholders to be implemented per-platform: marked with
  `/** NOTE: To be implemented by children */` (do not "fix" those as errors).
- `Linux/`: Linux SDL3 implementation of the generic API
  (`FLinuxApplication`, `FLinuxWindow`) plus `LinuxBackend.hpp`
  (`FLinuxBackend`: SDL subsystem lifetime and event pump).
- `Windows/`: Win32 implementation of the generic API
  (`FWindowsApplication`, `FWindowsWindow`). The factory enables Per-Monitor V2 before the first window;
  `WM_DPICHANGED` applies the suggested rectangle and `AdjustWindowRectExForDpi` keeps non-client metrics physical.
  No SDL3 dependency on Windows; native handles are exposed as `ENativeWindowSystem::Win32` (HWND in
  `NativeWindow`, HINSTANCE in `NativeDisplay`).
- Linux requests `SDL_WINDOW_HIGH_PIXEL_DENSITY`, reads logical size, physical size and content scale through SDL,
  and forwards resize, pixel-size and display-scale events.

## Keyboard events

`OnKeyDown`/`OnKeyUp` receive one `FGenericKeyEvent`: `Key` follows the active
layout, `PhysicalKey` names the US-QWERTY position of the key (the key under
Escape is `GraveAccent` on every layout), `Modifiers` is an `EModifierKey`
bitmask sampled with the event (Windows reports AltGr as `Control | Alt`).
Physical keys come from the single table in
`Private/Generic/PhysicalKeyTables.cpp`, shared by Win32 (set 1 scan codes) and
SDL (USB HID usages): add a key there, never in a platform file.

## Text input

`OnTextInput` receives one Unicode code point per typed character, separately
from key events (a single press usually produces both). It is off by default:
`FGenericApplication::SetTextInputEnabled` controls it on every platform, and
`DispatchTextInput` is the only delivery path (it also drops control
characters, which stay key events only). Win32 feeds it from `WM_CHAR`
(`DecodeUTF16` pairs the surrogates); SDL from `SDL_EVENT_TEXT_INPUT`, with
`SDL_StartTextInput`/`SDL_StopTextInput` applied per window. IME composition
preview is not exposed.

## Notes for agents

- Window/application types are `F`-prefixed framework objects, the scene
  graph stays out of this module (that's `Scene`, composed by `Runtime`).
- Platform differences stay behind the `Generic/` interfaces; call sites
  must not include platform-specific headers directly.
- SDL3 is linked only in this module (`ExternalDeps` in its meson.build);
  other modules must go through AppCore APIs.
