# Lumen: Agent Instruction Index

Lumen is a C++26 rendering engine (Epic Games / Unreal-style coding standard)
built with **Meson** inside a **repository-local toolchain**: a Nix flake
devshell on Linux/macOS, a portable MSYS2 UCRT64 under `.win-env/` on Windows.
`.envrc` activates the right one for the host OS. Code is organised as one
module per directory under `Source/`.

## Read on demand

Load the rule file for the area you are touching **before** editing, and
treat it as mandatory. Do not preload everything. Document paths are relative
to `.agents/`; an explicit `.agents/` prefix is equally valid.

| File | Read when… |
| --- | --- |
| `rules/coding-style.md` | writing or reviewing any C++ |
| `rules/core-first.md` | any new function/class/utility: check Core before writing |
| `rules/build.md` | configuring, compiling, running tests/benchmarks |
| `rules/testing.md` | adding or running tests or benchmarks |
| `workflows/git-workflow.md` | creating commits or PRs |
| `modules/<Module>.md` | working in `Source/<Module>/` (status, links, inventory) |
| `agents/` | agent definitions: `reviewer` orchestrator + `reviewer-safety`/`reviewer-norme` subagents, `documentation` auditor of the `.agents/` corpus, `test-writer` for unit-test authoring, and `perf-auditor` for measured performance audits (definitions in `agents/*.md`) |
| `commands/` | ready-made recipes: `build-debug`, `build-release`, `test`, `review`, `new-module` |
| `skills/` | procedural guides: `core-abstractions`, `scripting-and-console` (expose a service, an object or an actor type; write a mod; use the Lua console), `lua-modding` (learn Lua modding: `mod.toml`, capabilities, hooks, hot reload, Std API namespace guide, dev-console playground script), `debug-sanitizer`, `write-benchmarks`, `nix-workflow`, `windows-workflow`, `meson-build-customization` (declarative Meson mechanics: `ModuleDefinition` keys, target types) |

`opencode.json` is harness-internal agent configuration (subagent depth),
not a rule file; `agents/README.md` is an internal index.

## Session discipline (non-negotiable)

- **Re-read the full documentation at the start of EVERY message** — this
  index, the applicable `.agents/rules/` files, the touched module's
  `.agents/modules/<Module>.md`, and any plan under execution — before any
  edit, command, or reply. Not re-read
  means do not start: stop the session rather than work from memory.
- **No shader filename in C++.** A single shader file name anywhere in a
  `.cpp`/`.hpp` (literal, comment, dedicated config field, special-case
  validation or injection) is hardcoding and forbidden. GLSL `#include`s
  resolve generically through the documented loader (`modules/ShaderCompiler.md`:
  search roots + environment); providers never special-case an individual
  shader file. Verify with `rg` before declaring done.
- **Professional rigor.** Verify against code and docs before asserting;
  compile and run the relevant tests after every change; never leave a
  documented rule for the reviewer to catch.

## Modules

| Module | Status | Doc |
| --- | --- | --- |
| `Core` | built (shared library; includes the Maths types) | `modules/Core.md` |
| `RHI` | built (shared library; Null + validation backends) | `modules/RHI.md` |
| `RHIOpenGL` | built (OpenGL 4.6; EGL on Linux/macOS, WGL on Windows; full conformance matrix on Linux) | `modules/RHIOpenGL.md` |
| `Scene` | built (shared library) | `modules/Scene.md` |
| `Renderer` | built (shared library; execution facade + render graph sources) | `modules/Renderer.md` |
| `ShaderCompiler` | built (shared library; CPU frontend + declarative program library) | `modules/ShaderCompiler.md` |
| `ShadersTests` | built (executable; build-time validator of `ShaderFiles` programs and of the engine raster shader set) | `modules/ShadersTests.md` |
| `Shaders` | built (static library; owns `Lumen/Forward.glsl`, the shared shading libraries and the `Lumen/PathTracing/` GLSL, no C++ sources) | `modules/Shaders.md` |
| `Content` | built (static library; resources only: monospace font + OFL licence, `Lumen/Scripts/Std` hand-written LSP `---@meta` API declarations, `Lumen/ModTemplate`; no C++ sources) | `modules/Content.md` |
| `AppCore` | built (shared library) | `modules/AppCore.md` |
| `Runtime` | built (shared library; runtime loop, typed service bus and native providers) | `modules/Runtime.md` |
| `Launch` | built (shared library; pre-launch config, logger and Runtime hand-off) | `modules/Launch.md` |
| `UI` | built (`Plugin`; FreeType font atlas, 2D overlay geometry builder, the post feature that draws it and the layer provider `Overlay.SubmitLayer` / `RemoveLayer` / `AcquireFont`; lazy: nothing is built until the first layer) | `modules/UI.md` |
| `DevConsole` | built (`Plugin`, option `enable_console`; Lua-only developer console: a headless `Console.Execute`/`Output` provider over `Scripting`, with no command registry or builtins, its drop-down view and the on-screen debug display, both over `UI`) | `modules/DevConsole.md` |
| `Scripting` | built (`Plugin`, option `enable_script_bridge`; scripting layer: `IScriptLanguage`/`IScriptContext`, generated `FScriptApi` with permissions, language registry, Lua 5.5, persistent REPL services and structured `Mod.*` lifecycle API; sandboxed mods as engine modules with dependency order and hot reload) | `modules/Scripting.md` |
| `RHIVulkan` | source present but not compiled: commented out in `ModuleNames` (`Source/meson.build:26`); do not depend on it | `modules/RHIVulkan.md` |

A module is compiled only if listed in `ModuleNames` (`Source/meson.build`) and
has a `meson.build` in its `Source/` directory.

**Private dependencies:** `ModuleDefinition` accepts a `PrivateDepends` key.
It is compiled/linked into the module's target and its tests/benchmarks, but is
absent from the `declare_dependency()` consumed by clients. `Renderer` uses it
for `RHI`/`RHIOpenGL`; `Launch` and clients must never declare or include a
backend.

**Plugins:** a module of `Type` `'Plugin'` is an opt-in engine module, linked whole
into the games that list it in `Plugins` (`modules/Runtime.md`); only another plugin
may put it in `Depends`. `UI`, `DevConsole` and `Scripting` are the in-tree plugins: `LumenGameDefinition` lists `UI`
always, `DevConsole` unless `enable_console` is false and `Scripting` unless `enable_script_bridge` is false.
`DevConsole` depends on `Scripting`, so `enable_console=true` requires the script bridge.

**Games:** `Scripts/Meson/meson.build` supplies `LumenGameDefinition`. A game
combines it with `Name`, `SourceDir` and optional `ShaderFiles`/`Plugins`; central key
validation rejects unknown entries. The `Game` topology creates a public
`<Name>Module` static library and a `<Name>` executable with a generated entry
point, retaining bootstrap and shader registrars through `link_whole`.
`<Game/Game.hpp>` is the game SDK facade; games do not own a shader loader.

## Fast facts (always apply)

- Up to three build trees: `Build` (Debug, ASan+UBSan when available), `Build-Release`
  (Release, `-O3`, benchmarks enabled) and `Build-TSAN` (Debug, TSan).
  `Scripts/Windows/BuildMeson.ps1` probes sanitizer runtimes: without a TSan
  runtime it skips `Build-TSAN` (MSYS2 UCRT64 GCC ships none), and without
  ASan/UBSan it configures `Build` as plain Debug; `Scripts/Linux/BuildMeson.bash`
  is the Linux/Nix devshell script where all runtimes exist. Every tree that
  is configured must compile cleanly at the end of a task.
- `.agents/` is the canonical agent-documentation directory. `.kimi-code` and
  `.opencode` are symbolic links to it: never edit files through those paths;
  all agent-documentation changes must be made directly under `.agents/`.
- All commands run inside the active local toolchain (direnv loads it via
  `.envrc`: Nix devshell on Linux/macOS, MSYS2 UCRT64 on Windows; CI spells
  it out explicitly: `nix develop` on Linux, `.\Scripts\Windows\Setup.ps1
  -Command "meson …"` on Windows), e.g. `meson compile -C Build`. Never rely on
  globally installed compilers or build tools. The root `.gitignore` covers
  `Build/` and `Build-Release/` only; a locally created `Build-TSAN/` must be
  ignored separately or removed before committing.
- Reconfigure build trees **only** via `Scripts/Windows/BuildMeson.ps1` /
  `Scripts/Linux/BuildMeson.bash` from an activated environment: never hand-run
  `meson setup <tree> --reconfigure` as the routine refresh (`rules/build.md`).
- Before declaring a feature done, **launch its built executable from an unrelated
  working directory** and check the startup logs: a green test suite whose cwd
  happens to suit the binary proves nothing about real launches (`rules/testing.md`).
- Prefer the Lumen Core library over `std` (threads, locks, stop tokens,
  condition variables, containers, algorithms…). Use `std` only when Core has
  no equivalent yet: see `rules/core-first.md`.
- `VERSION.md` is a single line; `Scripts/Linux/Nix/package.nix:8` reads its first line as
  the project version. Keep it to one line.
- Test/benchmark binaries exit with **84** on failure, not 1.
