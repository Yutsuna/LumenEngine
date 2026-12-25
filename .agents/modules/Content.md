# Module: Content

- **Type:** static library (`Source/Content/meson.build`), depends on `Core`.
  Resources-only, same model as `Shaders`: no C++ sources, the archive is empty
  and the module only owns files. `LumenGameDefinition` lists it in `Depends`.
- **Status:** built. Listed after `Shaders` in `ModuleNames` (`Source/meson.build`).

## Role

Owns the non-code content the engine ships so that **no content lives in C++**
(same rule as GLSL in `modules/Shaders.md`): every consumer loads these files
through the filesystem, never from string literals or embedded arrays.

Content under `Public/Lumen/`:

- `Fonts/`: `JetBrainsMono-Regular.ttf` (monospace, SIL OFL 1.1) and its licence
  `OFL.txt`; the licence must always ship beside the font.
- `Scripts/Std/`: hand-written LuaLS `---@meta` type definitions for the script API
  (`_Lumen.lua` shared types and root `Lumen`, `Maths.lua` declaration of the native `Lumen.Maths` C++ table,
  one file per SDK bus namespace such as `World.lua`, `Mod.lua`, `Renderer.lua`). Pure declarations with empty
  function bodies: LSP metadata only (root `.luarc.json` lists this directory in `workspace.library`), never
  executed by the VM; `Lumen.Maths` itself is bound in C++ (`modules/Scripting.md`). Matrices remain arrays of
  4 columns of 4 numbers and vectors arrays of components, the form `FromValue`/`ToValue` read and write.
- `ModTemplate/`: the skeleton copied by `Mod.New`: `mod.toml` (reflected
  `FModDescriptor` schema; `@ModName@` is the placeholder to substitute) and the
  entry script `Main.lua` (`OnLoad` / `OnUpdate` / `OnUnload`).

## Packaging

Automatic by directory, nothing is declared per file: `Source/meson.build`
discovers `Public/**` (exported: copied beside every target and test binary,
`Public/`-relative path preserved) and `Private/**` (self; those of a game go in `<Game>.resources/`, which no other game reads) for the suffixes of the
single list `PackagedResourceExtensions` (`.glsl .vert .frag .ttf .otf .lua .toml
.txt`). The mechanism, collision errors and copies are suffix-agnostic: supporting a
new resource type means adding its suffix to that list. A consumer resolves
`<exe dir>/Lumen/Fonts/...` etc. through `Filesystem::GetExecutableDirectory()`, and what a game ships for itself through `Filesystem::GetExecutableResourceDirectory()`, named after the executable: rename both together.

## Tests

`Tests/Functional/Content/ContentPackagingTests.cpp`: font packaged as
TrueType, licence shipped, `Maths.lua` LSP metadata packaged, `mod.toml` parses through
`Parser::ReadTOML`, entry script has its lifecycle hook. Adding a `Std/*.lua` file requires a reconfigure (globbed at configure time).

## Notes for agents

- Reconfigure after adding files (globbed at configure time).
- Keep `.txt` out of other modules' `Public/`/`Private/` trees (it is packaged).
