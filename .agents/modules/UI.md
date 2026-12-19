# Module: UI

- **Type:** `Plugin` (static library linked whole into the games listing it in `Plugins`;
  `Source/UI/meson.build`). It has a `Public/` directory: another plugin (the view of `DevConsole`)
  builds frames with it and lists `UI` in its `Depends`.
- **Depends:** Core, Renderer, Runtime, ShaderCompiler, Shaders (the overlay program) and Content
  (the font). External dependency: FreeType (`freetype2` through pkg-config; `mingw-w64-ucrt-x86_64-freetype`
  in `Scripts/Windows/LumenDeps/Private/Deps.ps1`, `freetype` in `Scripts/Linux/Nix/deps.nix`).
- **Status:** built. Listed in `ModuleNames` (`Source/meson.build`) before `DevConsole`, and in
  `LumenGameDefinition`'s `Plugins` (`Scripts/Meson/meson.build`), so every game composes it.
- **Role:** 2D drawing over the finished image. It owns the font atlas, the geometry builder, the render
  feature that draws it and the provider that composites named layers. It draws nothing by itself and a
  game that never submits a layer pays nothing (see Lazy start).

## Configuration

`[PluginConfigs.UI]` or `--PluginConfigs.UI.<Field>=<value>` (`Private/OverlayConfig.hpp`, read with
`ReadPluginConfig`; unknown keys are errors):

| Field | Default | Meaning |
| --- | --- | --- |
| `bEnabled` | `true` | `false`: layers are ignored, `Overlay.AcquireFont` is unanswered, nothing is baked. |
| `FontFile` | `Lumen/Fonts/JetBrainsMono-Regular.ttf` | Font baked for the overlay, relative to the executable directory (packaged by `Content`). |
| `FontPixelHeight` | `16` | Logical reference height at unit scale; FreeType bakes at the rounded physical height required by the current window scale. |
| `PostFeatureOrder` | `1000` | Order among the renderer's post features; the lowest runs first. |

## Public surface (`Source/UI/Public/UI/`)

- `FontAtlas.hpp`: `FFontAtlas::Bake( FFontAtlasDesc )` / `BakeFromMemory`. A monospace R8 coverage atlas of
  Basic Latin, Latin-1 Supplement and Latin Extended-A/B (U+0020..U+024F, controls excluded). Any other code
  point resolves to U+FFFD, or to the font's missing-glyph box. One reserved cell is fully covered
  (`GetSolidUV`): rectangles sample it, so rectangles and glyphs share one pipeline. Immutable once baked;
  failures are `FFontAtlasError` (`InvalidDesc`, `FileUnreadable`, `InvalidFont`, `AtlasTooSmall`) naming the
  file or the size.
- `OverlayFont.hpp`: `FOverlayFont` joins the shared physical atlas, its generation and content scale to logical advance/line
  height. `ResolveOverlayFontPixelHeight` performs validated logical-to-physical height conversion for default and custom fonts.
- `OverlayFrame.hpp`: `FRenderOverlayFrame` (physical vertices, `UInt32` indices, draws), `FOverlayVertex` (32 bytes:
  pixel position, UV, premultiplied RGBA), `FOverlayDraw` (a run of indices under one scissor). Defined here:
  the renderer knows nothing about the overlay.
- `OverlayBuilder.hpp`: `FOverlayBuilder` records `AddRect`, `AddVerticalGradient` / `AddHorizontalGradient`
  (one quad per gradient with interpolated vertex colors), `AddText` (UTF-8 through `DecodeUTF8`; `\n`,
  `\t`; a malformed byte draws the fallback glyph), `MeasureText`, `PushScissor` / `PopScissor` (nested
  scissors intersect). Public coordinates and text metrics are logical UI units, origin top-left, y down; the builder
  converts them with the current content scale and snaps glyphs/scissors to physical pixels. Colors are straight
  `Maths::FColor`, the builder stores `FColor::Premultiplied()` in the physical frame vertices. `Reset` keeps the capacity, so a frame rebuilt
  every tick stops allocating.
- `ColorPalette.hpp`: `FCatppuccinPalette` and the four official flavors in `UI::Catppuccin` (`Latte`, `Frappe`,
  `Macchiato`, `Mocha`), 26 `Maths::FColor` entries each built with `FColor::FromHex`.
- `ColorTheme.hpp`: `FColorTheme`, the semantic color roles a surface draws with (`Background`, `BackgroundAlt`,
  `BackgroundDeep`, `Surface`, `Border`, `Control`, `Accent`, `AccentSecondary`, `Text`, `TextMuted`, `Error`,
  `Warning`, `Success`), and the built-in themes `UI::Themes::CatppuccinLatte`, `CatppuccinFrappe`,
  `CatppuccinMacchiato` and `CatppuccinMocha`.
- `OverlayRenderFeature.hpp`: `FOverlayRenderFeature`, an `IRenderFeature` registered as a post feature. It
  reads the newest `FOverlayRenderPacket` (physical frame + exact atlas generation) of a `Thread::TTripleBuffer` (the
  producer writes on the game thread, `Record` reads on the render thread), keeps drawing the last packet until a newer
  one arrives, replaces atlas texture/view/bindings on the render thread when its generation changes, and
  records one `ERenderLoadOp::Load` pass: premultiplied blending, dynamic scissor, two dynamic buffers that
  double when a frame outgrows them. `LoadShaders()` compiles the packaged overlay program and checks its
  inline-constant block (`LumenOverlay`, 16 bytes) against `FOverlayFrameConstants`.
- `OverlayService.hpp`: the topics (`Lumen::Topics::Overlay`): `SubmitLayer` / `RemoveLayer` (commands,
  `FOverlayLayer{ Name, Order, FontGeneration, Frame }`) and `AcquireFont` (request, a DPI-aware `FOverlayFont`; an
  optional `FontPath` bakes a font of the caller's own at the same content scale).

## Provider (`Source/UI/Private/`)

- `OverlayModule`: `FOverlayModule`, registered with `LUMEN_REGISTER_ENGINE_PLUGIN`. Layers live in an
  `FOverlayLayerStack` (ascending `Order`, ties keep the first submission; a layer is replaced in place by
  name). `Frame.PreRender` merges them into the writer slot of the mailbox, rebasing indices and draws, only
  when something changed.
- **Lazy start:** nothing is built until the first layer arrives. That first `SubmitLayer` bakes the font at the current
  window scale, compiles the program, creates the feature and registers it with `Renderer.AddPostFeature`; the last
  `RemoveLayer` releases the handle (the feature leaves the frame), and a later layer registers a fresh one.
  Producers reacquire `FOverlayFont` and rebuild their frames when `Window.Metrics` changes scale. Layers from another
  generation are excluded from the merged frame, so their UVs can never be read through the wrong atlas.
  If the font or the feature cannot be built, one error is logged and later layers are ignored.
- `OverlayErrorConversion`: `ConvertError( FFontAtlasError -> FRuntimeError )`.

## Shaders

`Source/Shaders/Private/Lumen/Overlay/` (the GLSL owner): `Layout/Frame.glsl` (attribute locations, atlas
binding, the `LumenOverlay` block: `Scale`, `Offset`) and `Programs/Overlay.vert` / `Overlay.frag`. The
program is loaded by directory scan like the path tracing one: no shader file name appears in the C++.
The post feature draws after the technique, including after the path tracing resolve, so it never enters an
accumulation history.

## Tests (`Source/UI/Tests/Functional/UI/`)

- `FontAtlasTests`: ranges, glyph coverage, fallback, solid texel, scaling, determinism, every failure path.
- `ThemeTests`: every Catppuccin flavor against its official hex values, semantic role mapping of the built-in
  themes.
- `OverlayBuilderTests`: quads, premultiplication, vertical and horizontal gradients (one quad, endpoint colors),
  scissor splitting and intersection, text advance, UTF-8, tabs, newlines, measuring, stable capacity after
  `Reset`.
- `OverlayLayerStackTests`: order, ties, replacement, index and draw rebasing, removal.
- `OverlayRenderFeatureTests`: a real renderer on the headless OpenGL device, read back pixel by pixel:
<<<<<<< Updated upstream
  rectangles, premultiplied blending, scissor, gradient interpolation, text confined to its cells, a live atlas
  generation replacement and an empty frame. OpenGL reads the target back bottom row first: the tests flip it.
=======
<<<<<<< Updated upstream
  rectangles, premultiplied blending, scissor, text confined to its cells, an empty frame. OpenGL reads the
  target back bottom row first: the tests flip it.
=======
  rectangles, premultiplied blending over what lies behind, text leaving its background intact, scissor, gradient interpolation, text confined to its cells, a live atlas
  generation replacement and an empty frame. OpenGL reads the target back bottom row first: the tests flip it.
>>>>>>> Stashed changes
>>>>>>> Stashed changes
- `OverlayModuleTests`: a real headless run: the post feature is registered with the first layer and released
  with the last (probed through the renderer's unique post-feature names), font acquisition, a disabled
  config.

## Notes for agents

- The tests found and fixed a defect of `RHIOpenGL`: buffer-to-texture and texture-to-buffer copies used
  GL's default 4-byte row alignment, which shears single-channel textures whose width is not a multiple
  of 4 (`modules/RHIOpenGL.md`).
- A producer lays its text out with the `FOverlayFont` it gets from `Overlay.AcquireFont`; the overlay draws with
  that very atlas and generation. Do not bake a second one for the same font.
- Overlay inputs are logical UI units and frames are physical. A producer reacts to `Window.Metrics` changes by
  submitting a new frame; the feature never stretches an old logical layout.
