---
name: Meson Build Customization
description: How to customise Lumen's declarative Meson build — every ModuleDefinition key, the three target topologies, generated export headers, MesonRGlobSourceFiles.py discovery, tests/benchmarks wiring, options and platform conditionals
---

# Meson build customization

Companion to `rules/build.md` (commands, build trees, toolchain, warning
policy), `commands/new-module.md` (scaffolding sequence), `skills/nix-workflow.md`
(where dependencies are declared) and `rules/testing.md` /
`skills/write-benchmarks.md` (the test/benchmark macros). **This page owns only
the declarative Meson mechanics**: how a `meson.build` is structured, which
keys exist, and which target each declaration produces. Do not duplicate
command recipes or toolchain facts here.

**Path convention.** Agent-doc paths under `rules/`, `commands/`, `skills/`,
`modules/`, `agents/` and `workflows/` are relative to `.agents/`
(`AGENTS.md:12-13`); repository paths under `Source/`, `Scripts/` and
`Build/` (plus root files) are relative to the repository root.
In tables, file-stem pointers are short
for the obvious file: `Core:18` = `Source/Core/meson.build:18`, `Private:13` =
`Source/Meson/Private/meson.build:13`, `Tests:60` =
`Source/Meson/Tests/meson.build:60`, and so on. Line numbers are evidence:
open the file before editing it.

---

## 1. Build graph at a glance

```
meson.build                 project(), default_options, -freflection
  ├─ subdir('Examples/')     declares ModuleDefinition like any module
  └─ subdir('Source/')
       ├─ subdir('Meson/')   helpers: ALL_WARNINGS, FileSystem, OSName,
       │                     SourceRoot, GlobalModules, GlobalTestModules,
       │                     PublicIncludes, ModuleDefinitions
       ├─ capture ModuleDefinition left by Examples (`Source:8`)
       ├─ foreach ModuleName : ModuleNames
       │     subdir(ModuleName)   declares ModuleDefinition
       │     copy it + derive SourceDirRel from SourceDir (`Source:32-34`)
       └─ subdir('Meson/Public')     pass 1: include dirs
          subdir('Meson/Private')    pass 2: targets + dependencies
          subdir('Meson/Tests')      pass 3: test() targets
          subdir('Meson/Benchmarks') pass 4: benchmark() targets
```

`subdir` order is load-bearing: an external module must be read **before**
`Source/` so its `ModuleDefinition` is still in scope (`Source:8`), helpers
must exist before any module file is read, and target passes must run after
every definition has been collected (`meson.build:22-23`, `Source:42-45`).

Stage files use a `#{ … #}` header with `Reads :` / `Writes :` lines, e.g.
`Source/Meson/Private/meson.build:1-9`. Keep it accurate when editing. One
current header is slightly off — trust the code, not the header:

| Stage | Header | Reality |
| --- | --- | --- |
| `Source/Meson/Benchmarks/meson.build:4` | omits `GlobalTestModules` | it is read at `:65-69` when `BenchmarkTestDependency` is true |

(The Tests header at `Source/Meson/Tests/meson.build:5-6` is accurate: it
lists `GlobalTestModules` — read at `:64` — and `GlobalModuleTargets`
(used at `:70-77`), not `GlobalModules`.)

## 2. The `ModuleDefinition` contract

Every module `meson.build` — under `Source/` or outside it, e.g.
`Examples/meson.build` — only declares a dictionary named exactly
`ModuleDefinition`. `Source/meson.build` copies those dictionaries and derives
`SourceDirRel` from each `SourceDir` (`Source:32-34,38-40`). A module that
defines no such variable breaks collection.

| Key | Read by | Effect | Default | Real example |
| --- | --- | --- | --- | --- |
| `Name` | `Public:10`, `Private:13`, `Tests:15`, `Benchmarks:15` | Key in `PublicIncludes` / `GlobalModules` / `GlobalTestModules`; target name `<Name>`, `<Name>Tests`, `<Name>Benchmarks`; suite name; export macro prefix | **mandatory** (no default; read via `.get('Name')`) | `Core:22` `'Core'` |
| `Type` | `Private:14` | Chooses one of three topologies (§3); unknown value → `error()` at `Private:274` | machinery: `'StaticLibrary'`; **scaffold: `'SharedLibrary'`** (`Scripts/Tools/NewModule.py:24`) | `Launch:8` `'SharedLibrary'` |
| `SourceDir` | `Source:33,39` | Absolute module dir (`meson.current_source_dir()`); `Source/` derives `SourceDirRel` from it with `FileSystem.relative_to` | **mandatory** | `Core:24`, `Examples:9` |
| `SourceDirRel` | derived at `Source:33,39`; read `Public:11`, `Private:15`, `Tests:16`, `Benchmarks:16` | Relative module dir under `SourceRoot`; stage files resolve it with `SourceRoot / <dir>` and compute includes via `FileSystem.relative_to`, so modules outside the engine tree work too | computed automatically from `SourceDir` | `Source/meson.build:33` |
| `Private` | `Private:19,24`; `Tests:19,50`; `Benchmarks:20,51` | Implementation dir: globbed sources + private include dir | `'Private'` | `Core:25` |
| `Public` | `Public:12` only | Public include dir exposed through `PublicIncludes` | `'Public'` | `Core:26` |
| `Tests` | `Tests:20,51` | Test source dir + custom-main detection | `'Tests'` | `RHI:53` |
| `Benchmarks` | `Benchmarks:21,52` | Benchmark source dir + custom-main detection | `'Benchmarks'` | `Scene:13` |
| `PrivateDepends` | `Private:103-107`; `Benchmarks:17` | Compiled/linked into the module and its tests/benchmarks, but excluded from `declare_dependency()` — clients cannot see the dep | `[]` | `Renderer:15` `['RHI','RHIOpenGL']` |
| `Depends` | `Private:16,91-95`; `Benchmarks:17,72-73` | Internal module deps resolved from `GlobalModules`; missing dep → `error()` at `Private:93`; also guards benchmark Core auto-link | `[]` | `RHI:54` `['Core']` (Maths types are part of Core, not a module) |
| `ExternalDeps` | `Private:115-116` | Appended to `ResolvedDependencies` (pkg-config / `dependency()` objects) | `[]` | `AppCore:9,20` (`sdl3`, `required : true`); `RHIOpenGL:9-32`; `RHIVulkan:7-11,21` |
| `ExtraTestSources` | `Tests:40` | Adds `files()` objects to discovered test sources | `[]` | `RHIOpenGL:34-50`; `Renderer:16` |
| `ExtraTestIncludeDirectories` | `Tests:62` | Adds `include_directories()` objects to the test target | `[]` | `RHIOpenGL:52`; `Renderer:17` |
| `ExtraTestDependencies` | `Tests:65` | Appends deps after the module's test dep (linked into the test binary) | `[]` | none in-tree — extension point |
| `TestBuildDepends` | `Tests:68-78` → `depends:` at `:98` | Build-only target names passed to `test(depends:)`: built before the test runs, never linked | `[]` | none in-tree — extension point (for fixtures loaded by path at runtime) |
| `TestEnvironment` | `Tests:66` → `env:` at `:97` | `KEY=VALUE` strings for `test()` | `[]` | `RHIVulkan:22-24`, `RHIOpenGL:53-55` (`LSAN_OPTIONS=suppressions=` + `meson.current_source_dir() / 'lsan.supp'`) |
| `ResourceFiles` | `Private:120-126` (`depends:` on every target); `Tests:81-86` | `files()` objects copied flat (by filename) beside the module target and the test binary via `fs.copyfile`; module targets and test targets depend on the copies, so targeted builds produce them | `[]` | `Examples/TriangleGame:16` (loose GLSL shaders loaded by name at runtime) |
| `ShaderFiles` | `Private:126-219` (after `ResourceFiles` handling) | `files()` objects forming `.vert`/`.frag` pairs by stem (orphans, duplicates and foreign extensions are configure errors; a file also listed in `ResourceFiles` is an error). Copies are staged module-scoped as `<Module>/<file>` beside the module target (one `custom_target` per module via `Scripts/Meson/CopyFile.py`), every program is cooked by the `ShadersTests` executable target (`custom_target` per program, fails the build on a broken forward interface), and a generated manifest unit (`GenerateShaderManifest.py`) registers the module's shader manifest at static-init. Requires `ShadersTests` earlier in `ModuleNames` so `GlobalModuleTargets` holds it; `StaticLibrary` modules are rejected at configure time (the linker would drop the registrar) | `[]` | `Examples/TriangleGame/meson.build` (`ShaderFiles : files('Shaders/Triangle.vert', 'Shaders/Triangle.frag')`) |
| `TestWorkdir` | `Tests:88-108` → `workdir:` at `:108` | `test()` working directory override; default is the project source root for every suite (binaries locate `ResourceFiles` copies from their own directory, never from the cwd) | source root | none in-tree — extension point |
| `ExtraBenchmarkSources` | `Benchmarks:41` | Adds sources to discovered benchmark sources | `[]` | `Renderer:18` |
| `ExtraBenchmarkIncludeDirectories` | `Benchmarks:63` | Adds include dirs to the benchmark target | `[]` | `Renderer:20` |
| `ExtraBenchmarkDependencies` | `Benchmarks:70` | Appends deps after the chosen module/test dep | `[]` | none in-tree — extension point |
| `TestsExcludeFiles` | `Private:8,49-85` | Removes named sources from discovered test targets; bad entries fail at configure time | `[]` | `Launch:14` `['Main.cpp']` |
| `BenchmarkTestDependency` | `Benchmarks:65` | `true` → link `GlobalTestModules` (implementation objects) instead of `GlobalModules` (shared lib) | `false` | `Renderer:21` `true` |
| `ExtraCppArgs` | `Private:118` | Appended to `ALL_WARNINGS` for the module's compile args (defines, extra flags) | `[]` | parent-project game modules passing `-D` defines |

Globals the machinery supplies, not definition keys:

| Symbol | Defined at | Used by |
| --- | --- | --- |
| `FileSystem = import('fs')` | `Meson:41` | `Source:33,39`, `Public:18`, `Private:27,33,64`, `Tests:24,43-44,59`, `Benchmarks:25,44-45,60` |
| `OSName = host_machine.system()` | `Meson:42` | `AppCore:8` |
| `SourceRoot = meson.project_source_root() / 'Source'` | `Meson:56` | `Source:33,39`, `Private:18`, `Tests:18`, `Benchmarks:19` |
| `ALL_WARNINGS` | `Meson:6-29,37-39` | all module targets via `CompileArguments`; `Tests:80,87-88`; `Benchmarks:77,84-85` |
| `ModuleDefinitions` | `Meson:58`, filled `Source:32-34,38-40` | all four stage files |
| `PublicIncludes` | `Meson:51`, filled `Public:23` | `Private:21`, `Tests:56`, `Benchmarks:57` |
| `GlobalModules` | `Meson:47`, filled `Private:281` | `Private:92,104`; `Benchmarks:68,72,74` |
| `GlobalTestModules` | `Meson:48`, filled `Private:282` | `Tests:64`; `Benchmarks:66` |
| `GlobalModuleTargets` | `Meson:50`, filled `Private:283` | `Tests:71-77` (resolves `TestBuildDepends` for `test(depends:)`) |
| `RuntimeLibraries` | `Meson:54`, filled `Private:227` | no in-tree consumer (the former example DLL-staging step is gone) |

`ALL_WARNINGS` is the single source of warning flags (`-Werror`,
`-Wconversion`, `-Wsign-conversion`, `-Wold-style-cast`, `-Wshadow`,
`-Wdouble-promotion`, `-fvisibility=hidden`, …) and `-Og` is appended when
`get_option('optimization') == '0'` (`Meson:37-39`). Any target built outside
the module system receives none of it (`rules/build.md:118-121`).

## 3. Registration contract

1. `ModuleNames` is an ordered list: `Source/meson.build:10-14` (`Core`,
   `RHI`, then `RHIOpenGL` — backends precede `Renderer` on every host),
   followed by `:16-25` (`Scene`, `Renderer`, `ShaderCompiler`, `AppCore`,
   `Runtime`, `Launch`, `TestPlugin`). `RHIVulkan` is commented out at `:24`
   and is not compiled; `TestPlugin` is listed but has no `Source/TestPlugin/`
   directory, so point 2's gate skips it.
2. A `Source/` module is compiled **only if** its name is in `ModuleNames`
   **and** `Source/<Name>/meson.build` exists — the `FileSystem.is_file` gate
   at `Source/meson.build:30`. An external module (e.g. `Examples`) is loaded
   by the root `subdir()` **before** `Source/` and collected from the scope
   (`Source:8,38-40`); its file only declares `ModuleDefinition`.
3. Dependency order *is* `ModuleNames` order: `GlobalModules` is filled only
   after a module's targets exist (`Private:281`), and `Depends` resolution
   fails with `error()` if a dependency has not been built yet
   (`Private:91-95`). Do not move a module earlier to "make it build".
4. Every definition is copied into `ModuleDefinitions`, never mutated; the
   copy gets `SourceDirRel` derived from its `SourceDir`
   (`Source:32-34,38-40`).
5. Source discovery runs at **configure time** through
   `Scripts/Meson/MesonRGlobSourceFiles.py` (`Private:34`, `Tests:25`,
   `Benchmarks:26`): after adding, deleting or renaming any `.cpp`/`.c`,
   reconfigure (prefer `Scripts/Windows/BuildMeson.ps1` /
   `Scripts/Linux/BuildMeson.bash`; see `rules/build.md:76-82` for a fresh
   tree).
6. Compile ≠ boot: being in `ModuleNames` does not register a runtime engine
   module, and there is no registration macro/manager. `Runtime::FEngineRuntime`
   is the composition root that creates, starts and stops its private
   providers; Launch only parses `Runtime::FEngineConfig`, transfers it to
   Runtime and passes the registered game bootstrap hook
   (`Launch::GetGameBootstrap()`) to the `Runtime::Run` configure overload,
   which invokes it before `Start` so a game can `AddModule` its modules
   (`modules/Runtime.md`, `modules/Launch.md`; `commands/new-module.md:30-39`).
7. New module names must not collide with PR scope tags (`commands/new-module.md:42-46`).

## 4. The three legal `Type` values

All target construction is in `Source/Meson/Private/meson.build`.

### `Executable` (`Private:120-186`)

- With `Private/Main.cpp`: `Main.cpp` goes into the executable; every other
  discovered source goes into a `static_library(<Name>Lib, …)` (`:149`) linked
  with `link_with :` into an `executable()` (`:158-166`). Without `Main.cpp`:
  all sources go straight into one `executable()` (`:173`).
- Shared kwargs: `include_directories`, `dependencies`, `cpp_args`, `c_args`
  (`ALL_WARNINGS`); `install : true` on the executable, `false` on the helper
  library.
- `ModuleDependency` links the helper library (or just includes+deps when
  there is none, `:181-184`); `ModuleTestDependency = ModuleDependency`
  (`:277-279`, shared with the `StaticLibrary` fallback below).
- No in-tree module selects `Executable` today: `Launch` is a `SharedLibrary`
  whose `TestsExcludeFiles : ['Main.cpp']` keeps `Main.cpp` out of test targets.

### `SharedLibrary` (`Private:187-257`)

- `configuration_data()` + `.set('MODULE', …)` (`:188-189`);
  `configure_file()` renders `Scripts/Meson/ExportTemplate.hpp.inl` into
  `<Module>Export.hpp` (`:191-195`). The generated header lands in the build
  tree (`Build/Source/Meson/Private/`) and is exposed through
  `include_directories('.')` on both public and private include lists
  (`:197-199`). Public classes must include it and use `<NAME>_EXPORT`.
- `BuildDefines = ['-D' + ModuleName.to_upper() + '_BUILD_SHARED']` (`:200`).
- `static_library(<Name>Impl, PrivateSources, …, pic : true,
  install : false)` (`:206`) carries the sources, include dirs, dependencies
  and `ALL_WARNINGS + BuildDefines`; `shared_library(<Name>, link_whole :
  ModuleImpl, …)` (`:215`) is only a wrapper — putting args on the wrapper
  instead is a no-op.
- `ModuleDependency` links the shared library (`:230`); `ModuleTestDependency`
  uses `link_whole : ModuleImpl` so tests reuse the same objects without
  exporting new symbols (`:235-239`). `TestsExcludeFiles` switches it to a
  separate `ModuleTestImpl` static library (`:241-256`, dependency at
  `:251-255`).
- `ExportTemplate.hpp.inl:8-13` has a `_USE_SHARED` / dllimport branch, but no
  code in this repo defines `_USE_SHARED`.
- On Windows (`OSName == 'windows'`) the wrapper is appended to
  `RuntimeLibraries` (`:226-228`); on other hosts this is disabled. The list
  currently has no in-tree consumer.
- Example: `Core:23`, `Launch:8`.

### `StaticLibrary` (`Private:258-275`)

- Single `static_library(<Name>, PrivateSources, …, install : true)` (`:259`),
  no generated export header, no `_BUILD_SHARED` define.
- `ModuleDependency` links it (`:267`); `ModuleTestDependency = ModuleDependency`
  (`:277-279`). No in-tree module selects this explicitly — it is the
  machinery's `.get()` fallback.

Any other string triggers `error('Unknown module type: …')` (`Private:274`).

## 5. Declarative builtins inventory

### Project, options, control flow

| Construct | Evidence | Notes |
| --- | --- | --- |
| `project()` | `meson.build:6-18` | `'Lumen'`, `'cpp'`, `'c'`; `default_options`; `meson_version : '>=1.10'`. The version comes from `Scripts/Linux/Nix/package.nix:8` reading `VERSION.md` |
| `add_project_arguments('-freflection', language : 'cpp')` | `meson.build:20` | project-wide; tooling strips it (`.clangd`) |
| `option()` | `meson.options:6-8` | `enable_testing`, `enable_benchmarking`, `enable_lto` |
| `get_option()` | `Meson:37` (`optimization`), `Tests:10`, `Benchmarks:10`, `Private:204` (`bindir`) | four options are consumed |
| `subdir()` / `subdir_done()` | `meson.build:22-23`; `Source:6,31,42-45`; `Tests:10`, `Benchmarks:10` | `subdir_done()` is the option-off early exit |
| `foreach` / `endforeach` | `Source:29-36`; `Public:9-24`; `Private:12-284` (+ inner `:34,91,103`); `Tests:14-101` (+ inner `:25,70`); `Benchmarks:14-97`; `RHIOpenGL:10-15` | — |
| `if` / `elif` / `else` / `endif` | `Source:30`; `Meson:37-39`; `Private:27,35,54,61,64,80,92,104,120,128,143,148,172,187,226,241,258,273,277`; `Tests:10-12,24-38,59-61,71-76`; `Benchmarks:10-12,25-39,60-62`; `AppCore:8-10`; `RHIVulkan:9-11` | `elif` only in the type dispatch |
| `error()` | `Private:93` (bad `Depends`), `Private:274` (bad `Type`) | fail at configure time, not later |
| `host_machine.system()` | cached as `OSName` at `Meson:42` | platform-specific deps/staging; not used to gate `ModuleNames` |

### Values and operators

| Construct | Evidence | Notes |
| --- | --- | --- |
| dict literals | every module file, e.g. `Core:21-30` | the `ModuleDefinition` variable |
| dict `+` | `Source:32-34,38-40` | `ModuleDefinition + { 'SourceDirRel' : FileSystem.relative_to(ModuleDefinition.get('SourceDir'), SourceRoot) }` |
| `.get(key, default)` | `Public:10-12`; `Private:13-19,49`; `Tests:15-20,50-51,62,65-66,70`; `Benchmarks:15-21,51-52,63,65-70` | always supply a default for optional keys |
| `.has_key()` | `Private:92,104`, `Benchmarks:71` | dependency validation / Core auto-link guard |
| `.contains()` | `Private:75`, `Benchmarks:73` | `not ModuleDependencies.contains('Core')` |
| `.length()` | `Private:138,143` | gates target creation |
| list/scalar `+=` | `Source:16,32,38`; `Meson:38`; `Private:28,44,70,76,98,110,115-116,128,132,198-199,227,281-283`; `Tests:35,40,47,57,60,62,65,77`; `Benchmarks:36,41,48,58,61,63,70,74`; `RHIOpenGL:13`; `RHIVulkan:10`; `AppCore:9` | scalar appends one element |
| `/` string path join | `Source:30`; `Meson:56`; `Private:18,19,63,121,187`; `Tests:18-20,43-44,47`; `Benchmarks:19-21,44-45,48`; `RHIVulkan:23`; `RHIOpenGL:54` | works on relative and absolute strings |
| `.format()` | `Public:14`; `Private:25,38,57,67,83,95,107,193,274`; `Tests:29,53,54,74,93`; `Benchmarks:30,54,55,80,90` | `@0@` placeholders |
| `.to_upper()` | `Private:189,200` | export macro prefix |
| `.strip()` | `Private:41`; `Tests:32`; `Benchmarks:33` | cleans `run_command().stdout()` |
| `.split('\n')` | `Private:41`; `Tests:32`; `Benchmarks:33` | turns the globber output into a list |
| backslash continuation | `Tests:43-44`; `Benchmarks:44-45,72-73` | put `or` / `and` at the start of the continued line |
| `#{ … #}` header comment | `meson.build:1-4`; `Private:1-7`; `Tests:1-7`; `Benchmarks:1-6` | stage files add `Reads:` / `Writes:` |

### Filesystem, discovery, targets

| Construct | Evidence | Notes |
| --- | --- | --- |
| `import('fs')`, `is_file()`, `is_dir()` | `Meson:41`; `Source:30`; `Public:19`; `Private:27,33,64`; `Tests:24,43-44,59`; `Benchmarks:25,44-45,60` | guards for optional dirs/files |
| `run_command(PythonInterpreter, SourceGlobber, path, check : false)` | `Private:34`; `Tests:25`; `Benchmarks:26` (`Scripts/Meson/MesonRGlobSourceFiles.py`) | configure-time discovery; `check : false` is deliberate |
| `files()` | `Private:44`; `Tests:35`; `Benchmarks:36`; `RHI:6-22,26-45` | wraps discovered paths and extra sources |
| `include_directories()` | `Public:20`; `Private:28,197-199`; `Tests:57,60`; `Benchmarks:58,61`; `RHI:23-24` | relative `'../../…'` and absolute paths |
| `dependency(name, required : true/false)` + `.found()` | `AppCore:9` (`sdl3`, required); `RHIVulkan:7-11`; `RHIOpenGL:10-15` | opportunistic pattern: guard `.found()` before appending; declare the package in `Scripts/Linux/Nix/deps.nix` too (`skills/nix-workflow.md`) |
| `declare_dependency()` | `Private:167,181,230,235,251,267` | kwargs: `include_directories`, `link_with` or `link_whole`, `dependencies` |
| `static_library()` | `Private:149,206,242,259` | `include_directories`, `dependencies`, `cpp_args`, `c_args`, `pic`, `install` |
| `shared_library()` | `Private:215` | `link_whole`, `dependencies`, `install` |
| `executable()` | `Private:158,173`; `Tests:82-90`; `Benchmarks:79-87` | `link_with`, `install`, `build_by_default : false` for tests/benchmarks |
| `configuration_data()` + `.set()` | `Private:188-189` | `MODULE` → uppercase name |
| `configure_file()` | `Private:191-195` | `input : Scripts/Meson/ExportTemplate.hpp.inl`, `output : '@0@Export.hpp'.format(...)` |
| `test()` | `Tests:92-99` | `workdir : meson.project_source_root()`, `suite : ModuleName`, `env : TestEnvironment`, `depends : TestBuildDepends`; default 30 s timeout |
| `benchmark()` | `Benchmarks:89-95` | same kwargs plus `timeout : 0` (`:89`) — long benchmarks otherwise kill whole suites |
| `meson.current_source_dir()` | module files at line 9; `RHIVulkan:23`; `RHIOpenGL:54` | module paths and LSAN suppression paths |
| `meson.project_source_root()` | `Meson:56`; `Private:192`; `Tests:47,95`; `Benchmarks:48,92` | shared tools/headers and test workdir |

## 6. Options and conditionals

| Mechanism | Evidence | Effect |
| --- | --- | --- |
| `get_option('optimization') == '0'` | `Meson:37-39` | appends `-Og` to `ALL_WARNINGS` so glibc `_FORTIFY_SOURCE` stays quiet |
| unconditional backend registration | `Source:10-14` | `RHIOpenGL` is in the first `ModuleNames` list on every host |
| `OSName == 'linux'` | `AppCore:6-10` | adds `dependency('sdl3', required : true)` |
| `dependency(..., required : false)` + `.found()` | `RHIOpenGL:10-15`; `RHIVulkan:6-11` | optional backends; flags only when pkg-config finds them |
| `get_option('enable_testing')` | `Tests:10-12` | `subdir_done()` when false |
| `get_option('enable_benchmarking')` | `Benchmarks:10-12` | `subdir_done()` when false; `Scripts/Windows/BuildMeson.ps1` enables it for release only |
| `enable_lto` | declared `meson.options:8` | **no consumer**: no `get_option('enable_lto')` and no `b_lto` anywhere. Do not promise `-Denable_lto` changes linking |
| project defaults | `meson.build:11-17` | `cpp_std=c++26`, `c_std=c23`, `default_library=shared`, `warning_level=0`, `b_ndebug=if-release` |

## 7. Tests and benchmarks wiring

- Sources under `Tests/` / `Benchmarks/` are globbed at configure time by
  `Scripts/Meson/MesonRGlobSourceFiles.py`; explicit extras come from `Extra*Sources` keys.
- A default `main` is appended from `Scripts/Meson/TestRunner.cpp` /
  `Scripts/Meson/BenchRunner.cpp` unless `Tests/Main.cpp`, `Tests/TestMain.cpp`,
  `Benchmarks/Main.cpp` or `Benchmarks/BenchmarkMain.cpp` exists
  (`Tests:43-48`; `Benchmarks:44-49`).
- Include dirs: module `Public/`, the `Tests/` or `Benchmarks/` dir, `Private/`
  if present, plus `Extra*IncludeDirectories`.
- Dependencies: `GlobalTestModules` (implementation objects for shared
  modules) or `GlobalModules`, plus `Extra*Dependencies`. Core is auto-linked
  into benchmarks only when `ModuleName != 'Core'`, `Core` exists and is not
  already in `Depends` (`Benchmarks:72-75`); tests must list `Core` themselves.
- `TestBuildDepends` names are resolved through `GlobalModuleTargets` and passed
  to `test(depends:)`: Meson builds those targets before the test runs without
  linking them. This is the mechanism for fixtures loaded by path at runtime,
  because `meson test --suite` rebuilds only the selected test binary and its
  declared `depends`. No in-tree module sets it today — it is an extension
  point.
- `BenchmarkTestDependency : true` makes a benchmark link the test dependency
  (`Renderer:21`) — needed when it exercises private/static implementation
  objects rather than the exported shared library.
- Failure exit code is **84**, never 1 — tests (`Scripts/Meson/TestRunner.cpp:32`,
  `rules/testing.md:34-35`) and benchmarks (`Scripts/Meson/BenchRunner.cpp:39`,
  `AGENTS.md:79`).

## 8. Extension recipes

1. **Add a pkg-config dependency**: declare the input in the right list of
   `Scripts/Linux/Nix/deps.nix` (`skills/nix-workflow.md`), then in the module file:
   `OptionalDeps = []; Dep = dependency('foo', required : false); if Dep.found()
   OptionalDeps += Dep; endif` and set `'ExternalDeps' : OptionalDeps`
   (pattern from `RHIVulkan:6-11,21`). Use `required : true` only when the
   module cannot work without it (`AppCore:9`).
2. **Add another module's test helpers to a suite**: export `files()` lists
   and `include_directories()` objects from that module's `meson.build`
   (`RHI:6-24`), then set `ExtraTestSources` / `ExtraTestIncludeDirectories`
   in the consumer (`RHIOpenGL:34-52`, `Renderer:16-17`). Because module files
   are read in `ModuleNames` order, only reference modules listed earlier.
3. **Add an environment variable to tests**: append `'KEY=VALUE'` to
   `TestEnvironment` (`RHIVulkan:22-24`). If the value points at a built file
   (a fixture, config, shader…), also name its target in `TestBuildDepends` so
   `meson test --suite` builds it before the test (no in-tree module uses
   `TestBuildDepends` yet).
4. **Add a benchmark-only dependency**: use `ExtraBenchmarkDependencies` or
   `ExtraBenchmarkIncludeDirectories` (`Benchmarks:63,70`); do not pollute
   `Depends`, which also feeds the production target.
5. **Hide a dependency from clients**: use `PrivateDepends` (e.g. `Renderer`'s
   `RHI`/`RHIOpenGL`) — it feeds the module and its tests, never
   `declare_dependency()`.
6. **Change a module's `Type`**: edit only its `meson.build` `Type` key, then
   check consumers of the module's `declare_dependency()` — switching to/from
   `SharedLibrary` changes symbol visibility and export-header generation.
7. **Add a new module**: follow `commands/new-module.md` first; this page
   supplies the full key table for step 3 of that command.

## 9. Pitfalls / anti-patterns

- Never edit generated files under `Build/`, `Build-Release/` or `Build-TSAN/`;
  reconfigure instead (`rules/build.md:50-55`).
- Never create a target outside the module passes — it loses `ALL_WARNINGS`
  including `-Werror` (`rules/build.md:118-121`).
- Do not put args on the `shared_library()` wrapper; they belong on the
  implementation `static_library()` (`Private:206-224`).
- Never hardcode a relative path such as `'../Examples'`; declare `SourceDir`
  with `meson.current_source_dir()` and let `Source:33,39` derive `SourceDirRel`.
- `Type` has two different defaults: machinery `StaticLibrary` vs scaffold
  `SharedLibrary` (`NewModule.py:24`). Always set it explicitly.
- Shared-module tests need `ModuleTestDependency` / `link_whole`; benchmarks
  need `BenchmarkTestDependency : true` if they link implementation objects.
- Benchmarks use `timeout : 0`; do not "fix" it to 30 s. Tests keep the default.
- `-Og` at `optimization : 0` and `b_ndebug=if-release` are deliberate — do
  not remove them as "debug leftovers".
- `enable_lto` is declared but unwired; do not treat it as a working knob.
- Missing `Depends` entries and unknown `Type` values are configure-time
  errors, not warnings (`Private:93,274`).
- Reconfigure after every source add/delete/rename: `MesonRGlobSourceFiles.py`
  runs at configure time.

## 10. Verification checklist

- [ ] Source modules listed in `ModuleNames` in dependency order; external
      modules loaded by the root `subdir()` before `Source/`.
- [ ] Every module file only declares `ModuleDefinition` and sets `SourceDir`
      to `meson.current_source_dir()`; `SourceDirRel` is never hardcoded.
- [ ] Every optional key uses `.get(key, default)` in the consumer.
- [ ] `Depends` names resolve to earlier modules; external packages exist in
      both `Scripts/Linux/Nix/deps.nix` and `dependency()`.
- [ ] `Type` set explicitly; export header and `<NAME>_EXPORT` used for
      `SharedLibrary`.
- [ ] Reconfigure after any `meson.build` or source change — choose the
      reconfigure route per `rules/build.md:76-82`.
- [ ] Every configured build tree compiles (`rules/build.md:26-32`).
- [ ] Relevant suites pass (`rules/testing.md:34-35`); failures report exit 84.
