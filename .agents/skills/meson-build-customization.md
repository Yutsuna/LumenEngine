---
name: Meson Build Customization
description: How to customise Lumen's declarative Meson build: every ModuleDefinition key, the four target topologies, generated export headers, MesonRGlobSourceFiles.py discovery, tests/benchmarks wiring, options and platform conditionals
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
  ├─ subdir('Scripts/Meson/') shared LumenGameDefinition defaults
  ├─ subdir('Examples/')     initializes ModuleDefinition = [], then each game
  │                          appends its LumenGameDefinition + overrides with `+=`
  └─ subdir('Source/')
       ├─ subdir('Meson/')   helpers: ALL_WARNINGS, FileSystem, OSName,
       │                     SourceRoot, GlobalModules, GlobalTestModules,
       │                     PublicIncludes, ModuleDefinitions
       ├─ foreach ModuleName : ModuleNames
       │     subdir(ModuleName)   declares ModuleDefinition
       │     copy it + derive SourceDirRel from SourceDir (`Source:32-33`)
       ├─ capture ExternalModuleDefinitions = ModuleDefinition before ModuleNames overwrites it (`Source:8`)
       ├─ foreach Definition : ExternalModuleDefinitions + derive SourceDirRel (`Source:40-44`)
       └─ subdir('Meson/Public')     pass 1: include dirs
          subdir('Meson/Private')    pass 2: targets + dependencies
          subdir('Meson/Tests')      pass 3: test() targets
          subdir('Meson/Benchmarks') pass 4: benchmark() targets
```

`subdir` order is load-bearing: `Examples/` must run **before** `Source/` so
its `ModuleDefinition` list (which each game appends to with `+=`, since all
`subdir()` calls share the parent scope) is captured at `Source:8` before the
`ModuleNames` loop overwrites `ModuleDefinition`, and collected at
`Source:40-44`; helpers must exist before any module file is read, and target
passes must run after every definition has been collected (`meson.build:22-24`,
`Source:52-55`).

Stage files use a `#{ … #}` header with `Reads :` / `Writes :` lines, e.g.
`Source/Meson/Private/meson.build:1-9`. Keep it accurate when editing. One
current header is slightly off: trust the code, not the header:

| Stage | Header | Reality |
| --- | --- | --- |
| `Source/Meson/Benchmarks/meson.build:4` | omits `GlobalTestModules` | it is read at `:65-69` when `BenchmarkTestDependency` is true |

(The Tests header at `Source/Meson/Tests/meson.build:5-9` is accurate: it
lists `GlobalTestModules` (read at `:67`) and `GlobalModuleTargets`,
used at `:73-80,127-129`, not `GlobalModules`.)

## 2. The `ModuleDefinition` contract

Every module produces a dictionary named exactly `ModuleDefinition`.
`Source/meson.build` copies those dictionaries and derives `SourceDirRel`
from each `SourceDir`. A module that defines no such variable breaks collection.
A game starts with `LumenGameDefinition`, supplied by `Scripts/Meson/meson.build`,
and adds its `Name`, `SourceDir` and optional `ShaderFiles` / `Plugins`. The central collector
checks every key against `KnownModuleKeys`; unknown keys are configure errors.
Meson has no project-defined function syntax, so the shared dictionary is the
supported declaration mechanism rather than a callable helper.

| Key | Read by | Effect | Default | Real example |
| --- | --- | --- | --- | --- |
| `Name` | `Public:10`, `Private:13`, `Tests:15`, `Benchmarks:15` | Key in `PublicIncludes` / `GlobalModules` / `GlobalTestModules`; target name `<Name>`, `<Name>Tests`, `<Name>Benchmarks`; suite name; export macro prefix | **mandatory** (no default; read via `.get('Name')`) | `Core:22` `'Core'` |
| `Type` | `Private:15` | Chooses one of five topologies (§4); unknown value → `error()` in the final type dispatch | machinery: `'StaticLibrary'`; **scaffold: `'SharedLibrary'`** (`Scripts/Tools/NewModule.py:24`); `LumenGameDefinition`: `'Game'` (`Scripts/Meson/meson.build:9`) | `Launch:8` `'SharedLibrary'` |
| `SourceDir` | `Source:35,41` | Absolute module dir (`meson.current_source_dir()`); `Source/` derives `SourceDirRel` from it with `FileSystem.relative_to` | **mandatory** | `Core:24`, `Examples:8` |
| `SourceDirRel` | derived at `Source:34-35,40-41`; read `Public:11`, `Private:16`, `Tests:19`, `Benchmarks:16` | Relative module dir under `SourceRoot`; stage files resolve it with `SourceRoot / <dir>` and compute includes via `FileSystem.relative_to`, so modules outside the engine tree work too | computed automatically from `SourceDir` | `Source/meson.build:35` |
| `Private` | `Private:20,25-26`; `Tests:22,53-56`; `Benchmarks:20,51,54` | Implementation dir: globbed sources + private include dir | `'Private'` | `Core:25` |
| `Public` | `Public:12` only | Public include dir exposed through `PublicIncludes` | `'Public'` | `Core:26` |
| `Tests` | `Tests:23,54` | Test source dir + custom-main detection | `'Tests'` | `RHI:53` |
| `Benchmarks` | `Benchmarks:21,52` | Benchmark source dir + custom-main detection | `'Benchmarks'` | `Scene:13` |
| `PrivateDepends` | `Private:104-112`; `Benchmarks:17` | Compiled/linked into the module and its tests/benchmarks, but excluded from `declare_dependency()`: clients cannot see the dep | `[]` | `Renderer:15` `['RHI','RHIOpenGL']` |
| `Plugins` | `Private` (dependency resolution) | `Game` only: names of `Type` `'Plugin'` modules linked whole into the executable and its tests. An unknown name, or a plugin whose required plugin is not listed, is a configure error | `['UI']`, plus `DevConsole` unless `enable_console` is false and `Scripting` unless `enable_script_bridge` is false (`GamePlugins` in `Scripts/Meson/meson.build`; console requires the bridge) | `Scripts/Meson/meson.build` |
| `Depends` | `Private:17,92-100`; `Benchmarks:17,72-74` | Internal module deps resolved from `GlobalModules`; missing dep → `error()` at `Private:93-97`; also guards benchmark Core auto-link | `[]` | `RHI:54` `['Core']` (Maths types are part of Core, not a module) |
| `ExternalDeps` | `Private:116-117` | Appended to `ResolvedDependencies` (pkg-config / `dependency()` objects) | `[]` | `AppCore:9,20` (`sdl3`, `required : true`); `RHIOpenGL:9-32`; `RHIVulkan:7-11,21` |
| `ExtraTestSources` | `Tests:43` | Adds `files()` objects to discovered test sources | `[]` | `RHIOpenGL:34-50`; `Renderer:20` |
| `ExtraTestIncludeDirectories` | `Tests:65` | Adds `include_directories()` objects to the test target | `[]` | `RHIOpenGL:52`; `Renderer:21`; `DevConsole` exposes `Scripting/Private` to its REPL fixture |
| `ExtraTestDependencies` | `Tests:68` | Appends deps after the module's test dep (linked into the test binary) | `[]` | none in-tree: extension point |
| `ExtraTestDepends` | `Tests:70-79` | Module **names** (not dependency objects) whose public `declare_dependency()` is linked into this module's test executable; resolved from `GlobalModules` after every module exists, so a test may consume a later module that depends on this one (module dependency direction is untouched) | `[]` | `Renderer:19` `['ShaderCompiler']` (PT shader set compiled by the loader in OpenGL tests) |
| `TestBuildDepends` | `Tests:73-81` → `depends:` at `:147` | Build-only target names passed to `test(depends:)`: built before the test runs, never linked | `[]` | `Renderer:16` `['Shaders']` (packaged PT GLSL beside the test binary) |
| `TestEnvironment` | `Tests:69` → `env:` at `:146` | `KEY=VALUE` strings for `test()` | `[]` | `RHIVulkan:22-24`, `RHIOpenGL:53-55` (`LSAN_OPTIONS=suppressions=` + `meson.current_source_dir() / 'lsan.supp'`) |
| `ResourceFiles` | `Private:126-128`; `Tests:84-99` | `files()` objects copied flat beside the module target. Tests share `fs.copyfile()` targets, whose actual copied files are tracked by Meson; `GlobalTestResourceTargets`/`GlobalTestResourceInputs` deduplicate identical inputs and reject different resources with the same output name. Shader packaging is **not** this key: it is automatic by directory — `Source/meson.build` discovers `Public/**` (exported: structured copies beside every target/test binary) and `Private/**` (self: beside the owning module's targets/tests only, under `<Name>.resources/` for a `Game`) files whose suffix is in the single `PackagedResourceExtensions` list (`.glsl .vert .frag .ttf .otf .lua .toml .txt`) into the global `ExportedPackagedShaders`/`PrivatePackagedShaders` dicts (despite their names they carry every packaged resource); no module declares shader files, conflicts are configure errors, and a loader search root over the packaged tree resolves `<Lumen/...>` by filesystem. | `[]` | none in-tree |
| `TestResourceFiles` | `Tests:84` | Additional files staged only beside the test binary, with the same collision checks. `LumenGameDefinition` uses it for `Forward.glsl`. | `[]` | `Scripts/Meson/meson.build:13` |
| `ShaderFiles` | `Private:134-224` (after `ResourceFiles` handling) | `files()` objects forming `.vert`/`.frag` pairs by stem (orphans, duplicates and foreign extensions are configure errors; a file also listed in `ResourceFiles` is an error). Copies are staged module-scoped as `<Module>.resources/<file>` (suffix `ModuleResourceDirSuffix` in `Source/Meson/meson.build`; a bare `<Module>` directory collides with the `<Module>` executable on hosts without an executable suffix) beside the module target (one `custom_target` per module via `Scripts/Meson/CopyFile.py`), every program is cooked by the `ShadersTests` executable target (`custom_target` per program, fails the build on a broken forward interface), and a generated manifest unit (`GenerateShaderManifest.py`) registers the module's shader manifest at static-init. Requires `ShadersTests` earlier in `ModuleNames` so `GlobalModuleTargets` holds it; `StaticLibrary` modules are rejected at configure time (the linker would drop the registrar) | `[]` | `Examples/TriangleGame/meson.build` (`ShaderFiles : files('Shaders/Triangle.vert', 'Shaders/Triangle.frag')`) |
| `TestWorkdir` | `Tests:123` → `workdir:` at `:144` | `test()` working directory override; default is the project source root for every suite (binaries locate `ResourceFiles` copies from their own directory, never from the cwd) | source root | none in-tree: extension point |
| `TestTimeout` | `Tests:208` → `timeout:` at `:216` | `test()` timeout in seconds, for suites whose software-OpenGL or sanitizer runs exceed the default | `120` | `Renderer` `600` |
| `ExtraBenchmarkSources` | `Benchmarks:41` | Adds sources to discovered benchmark sources | `[]` | `Renderer:24` |
| `ExtraBenchmarkIncludeDirectories` | `Benchmarks:63` | Adds include dirs to the benchmark target | `[]` | `Renderer:26-27` |
| `ExtraBenchmarkDependencies` | `Benchmarks:70` | Appends deps after the chosen module/test dep | `[]` | none in-tree: extension point |
| `ExtraBenchmarkDepends` | `Benchmarks:72-81` | Module **names** resolved from `GlobalModules` and linked into the benchmark executable, same late-resolution contract as `ExtraTestDepends` | `[]` | `Renderer:29` `['ShaderCompiler']` |
| `BenchmarkPackagedShaders` | `Benchmarks:84-119` → `depends:` at `:147` | Module names whose private packaged shader trees (plus the exported `<Lumen/...>` tree) are copied beside the benchmark executable before it runs — benchmarks have no `TestBuildDepends`, so loaders resolving from `Filesystem::GetExecutableDirectory()` find the same layout as tests | `[]` | `Renderer:30` `['Shaders']` |
| `TestsExcludeFiles` | `Private:8,50-87` | Removes named sources from discovered test targets; bad entries fail at configure time | `[]` | `Launch:14` `['Main.cpp']` |
| `BenchmarkTestDependency` | `Benchmarks:65` | `true` → link `GlobalTestModules` (implementation objects) instead of `GlobalModules` (shared lib) | `false` | `Renderer:28` `true` |
| `ExtraCppArgs` | `Private` compile-argument pass; `Tests` compile-argument pass | Appended to `ALL_WARNINGS` for the module and its tests. `Game` derives `-DLUMEN_MODULE_NAME` centrally from `Name` and exports it to consumers. | `[]` | parent-project modules passing `-D` defines |

Globals the machinery supplies, not definition keys:

| Symbol | Defined at | Used by |
| --- | --- | --- |
| `FileSystem = import('fs')` | `Meson:41` | `Source:32,35,41`, `Public:15,19`, `Private:26-28,34,63-87`, `Tests:27,46-47,56-57,62,85,93` and `Benchmarks:25,44-45,54-55,60` |
| `OSName = host_machine.system()` | `Meson:42` | `AppCore:8`; `Private:346,368` |
| `SourceRoot = meson.project_source_root() / 'Source'` | `Meson:60` | `Source:35,41`, `Private:19`, `Tests:21`, `Benchmarks:19` |
| `ALL_WARNINGS` | `Meson:6-29,37-39` | all module targets via `CompileArguments`; `Tests:129,136-137`; `Benchmarks:77,84-85` |
| `ModuleDefinitions` | declared `Meson:62`, filled `Source:34-35,40-42` | all four stage files |
| `PublicIncludes` | `Meson:55`, filled `Public:23` | `Private:22`, `Tests:59`, `Benchmarks:57` |
| `GlobalModules` | `Meson:49`, filled `Private:423` | `Private:99,111`; `Benchmarks:68,72,74` |
| `GlobalTestModules` | `Meson:50`, filled `Private:424` | `Tests:67`; `Benchmarks:66` |
| `GlobalModuleTargets` | `Meson:52`, filled `Private:425` | `Tests:73-80,119-121`; `Private:201-204` (locates `ShadersTests`) |
| `GlobalTestResourceTargets` / `GlobalTestResourceInputs` | `Meson:53-54`, filled `Tests:83-99` | Shared test-resource copies and their source paths; prevents duplicate outputs and detects same-name conflicts. |
| `KnownModuleKeys` | `Meson:63-70` | Allow-list checked at `Source:44-50`; rejects misspelled or unsupported keys. |
| `GlobalPluginDependencies` / `GlobalPluginRequirements` | declared in `Meson`, filled by the `Plugin` branch of `Private` | `Private` (`Game` linking and validation, plugin test dependencies) |
| `RuntimeLibraries` | `Meson:58`, filled `Private:368-370` | no in-tree consumer (the former example DLL-staging step is gone) |

`ALL_WARNINGS` is the single source of warning flags (`-Werror`,
`-Wconversion`, `-Wsign-conversion`, `-Wold-style-cast`, `-Wshadow`,
`-Wdouble-promotion`, `-fvisibility=hidden`, …) and `-Og` is appended when
`get_option('optimization') == '0'` (`Meson:37-39`). Any target built outside
the module system receives none of it (`rules/build.md:118-121`).

## 3. Registration contract

1. `ModuleNames` is an ordered list: `Source/meson.build:10-14` (`Core`,
   `RHI`, then `RHIOpenGL`: backends precede `Renderer` on every host),
   followed by `:16-27` (`Scene`, `Renderer`, `ShaderCompiler`, `ShadersTests`,
   `Shaders`, `AppCore`, `Runtime`, `Launch`). `RHIVulkan` is commented out and
   is not compiled.
2. A `Source/` module is compiled **only if** its name is in `ModuleNames`
   **and** `Source/<Name>/meson.build` exists: the `FileSystem.is_file` gate
   at `Source/meson.build:30`. External games under `Examples/` are loaded by
   the root `subdir()` **before** `Source/`: `Examples/meson.build` initializes
   `ModuleDefinition = []` and each game appends its dictionary with
   `ModuleDefinition += LumenGameDefinition + { … }` (captured at `Source:8`,
   collected at `Source:40-44`).
3. Dependency order *is* `ModuleNames` order: `GlobalModules` is filled only
   after a module's targets exist (`Private:423`), and `Depends` resolution
   fails with `error()` if a dependency has not been built yet
   (`Private:92-100`). Do not move a module earlier to "make it build".
4. Every definition is copied into `ModuleDefinitions`, never mutated; the
   copy gets `SourceDirRel` derived from its `SourceDir`
   (`Source:32-33,40-44`).
5. Source discovery runs at **configure time** through
   `Scripts/Meson/MesonRGlobSourceFiles.py` (`Private:35`, `Tests:28`,
   `Benchmarks:26`): after adding, deleting or renaming any `.cpp`/`.c`,
   reconfigure (prefer `Scripts/Windows/BuildMeson.ps1` /
   `Scripts/Linux/BuildMeson.bash`; see `rules/build.md:76-82` for a fresh
   tree).
6. Compile ≠ boot: being in `ModuleNames` does not register a runtime engine
   module. The one opt-in path is a `Plugin` module using
   `LUMEN_REGISTER_ENGINE_PLUGIN` and listed in a game's `Plugins`.
   `Runtime::FEngineRuntime` is the composition root that creates, starts and
   stops its private providers and those plugins; Launch only parses `Runtime::FEngineConfig`, transfers it to
   Runtime and passes the registered game bootstrap hook
   (`Launch::GetGameBootstrap()`) to the `Runtime::Run` configure overload,
   which invokes it before `Start` so a game can `AddModule` its modules
   (`modules/Runtime.md`, `modules/Launch.md`; `commands/new-module.md:30-39`).
7. New module names must not collide with PR scope tags (`commands/new-module.md:42-46`).

## 4. The five legal `Type` values

All target construction is in `Source/Meson/Private/meson.build`.

### `Executable` (`Private:226-290`)

- With `Private/Main.cpp`: `Main.cpp` goes into the executable; every other
  discovered source goes into a `static_library(<Name>Lib, …)` (`:251-259`)
  linked with `link_with :` into an `executable()` (`:263-271`). Without
  `Main.cpp`: all sources go straight into one `executable()` (`:246-249,278-285`).
- Shared kwargs: `include_directories`, `dependencies`, `cpp_args`, `c_args`
  (`ALL_WARNINGS`); `install : true` on the executable, `false` on the helper
  library.
- `ModuleDependency` links the helper library (or just includes+deps when
  there is none, `:272-289`); `ModuleTestDependency = ModuleDependency`
  (`:419-421`, shared with the `StaticLibrary` fallback below).
- `ShadersTests` explicitly selects this topology for its build-time shader
  validator (`Source/ShadersTests/meson.build:8`; `modules/ShadersTests.md`).
  `Launch` remains a `SharedLibrary` whose `TestsExcludeFiles : ['Main.cpp']`
  keeps `Main.cpp` out of test targets.

### `Game` (`Private:292-329`)

- `LumenGameDefinition` fixes `Private`/`Public`, the SDK dependencies and test
  resources. `Name` is the only module identity; `ExtraCppArgs` is not needed for it.
- `<Name>Module` is a static library containing the game, its public API and the
  generated shader manifest (`:298-305`). `GlobalModules[<Name>]` exposes it
  with `link_with` (`:318-323`).
- `<Name>` is the executable, using `GameMain.cpp.inl` through `configure_file`
  and `link_whole` on the game library so the bootstrap and manifest registrars
  survive the link (`:293-317`). `GlobalModuleTargets[<Name>]` references the
  executable (`:425`).
- Tests use `link_whole` on the game library (`:324-329`) to exercise the real
  manifests. Their own copies of module-scoped shaders and `Forward.glsl` are
  staged beside the test executable (`Tests:83-121`). `LUMEN_MODULE_NAME` is
  derived centrally for the game, executable and consumers (`Private:119-123`),
  not duplicated in the example's build file.

### `SharedLibrary` (`Private:331-398`)

- `configuration_data()` + `.set('MODULE', …)` (`:332-333`);
  `configure_file()` renders `Scripts/Meson/ExportTemplate.hpp.inl` into
  `<Module>Export.hpp` (`:335-339`). The generated header lands in the build
  tree (`Build/Source/Meson/Private/`) and is exposed through
  `include_directories('.')` on both public and private include lists
  (`:341-343`). Public classes must include it and use `<NAME>_EXPORT`.
- `BuildDefines = ['-D' + ModuleName.to_upper() + '_BUILD_SHARED']` (`:344`).
- `static_library(<Name>Impl, PrivateSources, …, pic : true,
  install : false)` (`:348-356`) carries the sources, include dirs, dependencies
  and `ALL_WARNINGS + BuildDefines`; `shared_library(<Name>, link_whole :
  ModuleImpl, …)` (`:357-366`) is only a wrapper: putting args on the wrapper
  instead is a no-op.
- `ModuleDependency` links the shared library (`:372-376`);
  `ModuleTestDependency` uses `link_whole : ModuleImpl` so tests reuse the same
  objects without exporting new symbols (`:377-381`). `TestsExcludeFiles`
  switches it to a separate `ModuleTestImpl` static library (`:383-398`).
- `ExportTemplate.hpp.inl:8-13` has a `_USE_SHARED` / dllimport branch, but no
  code in this repo defines `_USE_SHARED`.
- On Windows (`OSName == 'windows'`) the wrapper is appended to
  `RuntimeLibraries` (`:368-370`); on other hosts this is disabled. The list
  currently has no in-tree consumer.
- Example: `Core:23`, `Launch:8`.

### `StaticLibrary` (`Private:400-413`)

- Single `static_library(<Name>, PrivateSources, …, install : true)` (`:401-408`),
  no generated export header, no `_BUILD_SHARED` define.
- `ModuleDependency` links it (`:409-413`); `ModuleTestDependency =
  ModuleDependency` (`:419-421`). `Shaders` explicitly selects this topology
  (`Source/Shaders/meson.build:8`); the machinery's fallback is at `Private:15`.

### `Plugin`

- An opt-in engine module: a `static_library(<Name>, …)` compiled with
  `-DLUMEN_MODULE_NAME` and `-DLUMEN_PLUGIN_DEPENDENCIES` (its `Depends` that are
  plugins, comma-separated; the Runtime starts them first).
- Only another plugin may name it in `Depends`/`PrivateDepends`; a game lists it in
  `Plugins`, which links it `link_whole` so its registrar survives. Declare it in
  `ModuleNames` after its dependencies. Its own tests link it whole, with every plugin it
  requires directly or through another plugin (`AllRequiredPlugins`); a game listing it must
  list those too.

Any other string triggers `error('Unknown module type: …')` (`Private:415-416`).

## 5. Declarative builtins inventory

### Project, options, control flow

| Construct | Evidence | Notes |
| --- | --- | --- |
| `project()` | `meson.build:6-18` | `'Lumen'`, `'cpp'`, `'c'`; `default_options`; `meson_version : '>=1.10'`. The version comes from `Scripts/Linux/Nix/package.nix:8` reading `VERSION.md` |
| `add_project_arguments('-freflection', language : 'cpp')` | `meson.build:20` | project-wide; tooling strips it (`.clangd`) |
| `option()` | `meson.options:6-9` | `enable_testing`, `enable_benchmarking`, `enable_script_bridge`, `enable_console`, `enable_lto` |
| `get_option()` | `Meson:31,37` (`buildtype`, `optimization`), `Tests:13`, `Benchmarks:10`, `Private:346` (`bindir`) | `enable_lto` has no consumer |
| `subdir()` / `subdir_done()` | `meson.build:22-24`; `Source:6,33,52-55`; `Tests:13-15`, `Benchmarks:10-12` | `subdir_done()` is the option-off early exit |
| `foreach` / `endforeach` | `Source:31-38,44-50`; `Public:9-24`; `Private:13-426`; `Tests:17-150`; `Benchmarks:14-97`; `RHIOpenGL:10-15` | None |
| `if` / `elif` / `else` / `endif` | `Source:32,46`; `Meson:31-39`; `Private:28-421`; `Tests:13-129`; `Benchmarks:10-75`; `AppCore:8-10`; `RHIVulkan:9-11` | `elif` is used for shader extensions and type dispatch |
| `error()` | `Source:47` (unknown definition key), `Private:93-97` (bad `Depends`), `Private:415-416` (bad `Type`) | fail at configure time, not later |
| `host_machine.system()` | cached as `OSName` at `Meson:42` | platform-specific install paths; not used to gate `ModuleNames` |

### Values and operators

| Construct | Evidence | Notes |
| --- | --- | --- |
| dict literals | every module file, e.g. `Core:21-30` | the `ModuleDefinition` variable |
| dict `+` / list `+=` | `Examples/TriangleGame:6-13`; `Source:32-33,40-44` | game defaults, game list accumulation and the derived `SourceDirRel` |
| `.get(key, default)` | `Public:10-12`; `Private:14-20,50,104,119,126,134`; `Tests:18-23,43,65-69,123`; `Benchmarks:15-21,41,63,65,70` | always supply a default for optional keys |
| `.has_key()` | `Private:93,104,201`, `Tests:74,86`, `Benchmarks:72` | dependency, shader-tool and resource validation |
| `.contains()` | `Source:46`; `Private:76,149,165,175`; `Benchmarks:73` | key validation, exclusions and duplicate detection |
| `.length()` | `Private:51,136,246,251`; `Tests:45`; `Benchmarks:43` | gates target and resource creation |
| list/scalar `+=` | `Source:16,34,40`; `Meson:38`; `Private:423-425`; `Tests:43,60,63,65,68,80,99,116,121`; `Benchmarks:36,41,58,63,70,74` | scalar `+=` appends one element |
| `/` string path join | `Source:32`; `Meson:45-47,60`; `Private:19-20,26`; `Tests:21-23,46-47,91,108`; `Benchmarks:19-21,44-45`; `RHIVulkan:23`; `RHIOpenGL:54` | works on relative and absolute strings |
| `.format()` | `Private:38-40,95-96,416`; `Tests:30-31,88-89,86,132,142`; `Benchmarks:29-30,80,90` | `@0@` placeholders |
| `.to_upper()` | `Private:333,344` | export macro prefix |
| `.strip()` | `Private:39,43`; `Tests:31,35`; `Benchmarks:28,33` | cleans `run_command().stdout()` and error output |
| `.split('\n')` | `Private:42`; `Tests:35`; `Benchmarks:33` | turns the globber output into a list |
| backslash continuation | `Tests:46-47`; `Benchmarks:44-45,72-73` | put `or` / `and` at the start of the continued line |
| `#{ … #}` header comment | `meson.build:1-4`; `Private:1-11`; `Tests:1-11`; `Benchmarks:1-8` | stage files add `Reads:` / `Writes:` |

### Filesystem, discovery, targets

| Construct | Evidence | Notes |
| --- | --- | --- |
| `import('fs')`, `is_file()`, `is_dir()` | `Meson:41`; `Source:32`; `Public:19`; `Private:28,34,63`; `Tests:27,46-47,62`; `Benchmarks:25,44-45,60` | guards for optional dirs/files |
| `run_command(PythonInterpreter, SourceGlobber, path, check : false)` | `Private:35`; `Tests:28`; `Benchmarks:26` (`Scripts/Meson/MesonRGlobSourceFiles.py`) | configure-time discovery; `check : false` is deliberate |
| `files()` | `Private:45`; `Tests:38,50`; `Benchmarks:36,48`; `RHI:6-22,26-45` | wraps discovered paths and extra sources |
| `include_directories()` | `Public:20`; `Private:29,341`; `Tests:60,63`; `Benchmarks:58,61`; `RHI:23-24` | relative `'../../…'` and absolute paths |
| `dependency(name, required : true/false)` + `.found()` | `AppCore:9` (`sdl3`, required); `RHIVulkan:7-11`; `RHIOpenGL:10-15` | opportunistic pattern: guard `.found()` before appending; declare the package in `Scripts/Linux/Nix/deps.nix` too (`skills/nix-workflow.md`) |
| `declare_dependency()` | `Private:272-276,286-289,318-329,372-380,393-397,409-413` | kwargs: `include_directories`, `link_with` or `link_whole`, `dependencies`, game `compile_args` |
| `static_library()` | `Private:252,298,348,385,401` | `include_directories`, `dependencies`, `cpp_args`, `c_args`, `pic`, `install` |
| `shared_library()` | `Private:357-366` | `link_whole`, `dependencies`, `install`, `install_dir` |
| `executable()` | `Private:263,278,309`; `Tests:131-139`; `Benchmarks:79-87` | `link_with`, `link_whole`, `install`, `build_by_default : false` for tests/benchmarks |
| `configuration_data()` + `.set()` | `Private:332-333` | `MODULE` → uppercase name |
| `configure_file()` | `Private:293-297,335-339` | copies `GameMain.cpp.inl` or renders `ExportTemplate.hpp.inl` |
| `test()` | `Tests:210-218` | `workdir : TestWorkdir`, `suite : ModuleName`, `env : TestEnvironment`, `depends : TestBuildDepends`, `timeout : TestTimeout` (120 s default) |
| `benchmark()` | `Benchmarks:89-95` | same kwargs plus `timeout : 0` (`:94`): long benchmarks otherwise kill whole suites |
| `meson.current_source_dir()` | module files, e.g. `Core:24`, `Examples:8`; `RHIVulkan:23`; `RHIOpenGL:54` | module paths and LSAN suppression paths |
| `meson.project_source_root()` | `Meson:45-47,60`; `Private:205,294`; `Tests:50,91,108,123`; `Benchmarks:48,92` | shared tools/headers, shader paths and test workdir |

## 6. Options and conditionals

| Mechanism | Evidence | Effect |
| --- | --- | --- |
| `get_option('optimization') == '0'` | `Meson:37-39` | appends `-Og` to `ALL_WARNINGS` so glibc `_FORTIFY_SOURCE` stays quiet |
| unconditional backend registration | `Source:10-14` | `RHIOpenGL` is in the first `ModuleNames` list on every host |
| `OSName == 'linux'` | `AppCore:6-10` | adds `dependency('sdl3', required : true)` |
| `dependency(..., required : false)` + `.found()` | `RHIOpenGL:10-15`; `RHIVulkan:6-11` | optional backends; flags only when pkg-config finds them |
| `get_option('enable_testing')` | `Tests:13-15` | `subdir_done()` when false |
| `get_option('enable_benchmarking')` | `Benchmarks:10-12` | `subdir_done()` when false; `Scripts/Windows/BuildMeson.ps1` enables it for release only |
| `get_option('enable_console')` | `Source/meson.build` (adds `DevConsole` to `ModuleNames`), `Scripts/Meson/meson.build` (the games' `Plugins`) | with `false` the plugin is neither built nor linked |
| `get_option('enable_script_bridge')` | `Source/meson.build` (adds `Scripting` to `ModuleNames`), `Scripts/Meson/meson.build` (the games' `Plugins`), `Source/Meson/meson.build` (`-DLUMEN_WITH_SCRIPT_BRIDGE`) | with `false` no bus codec is installed and the plugin is neither built nor linked |
| `get_option('enable_console')` + `get_option('enable_script_bridge')` | `Source/meson.build`, `Source/DevConsole/meson.build` | Console requires the bridge; `DevConsole` lists `Scripting` in `Depends`, so the REPL starts first and the incompatible options fail at configure time |
| `enable_lto` | declared `meson.options` | **no consumer**: no `get_option('enable_lto')` and no `b_lto` anywhere. Do not promise `-Denable_lto` changes linking |
| project defaults | `meson.build:11-17` | `cpp_std=c++26`, `c_std=c23`, `default_library=shared`, `warning_level=0`, `b_ndebug=if-release` |

## 7. Tests and benchmarks wiring

- Sources under `Tests/` / `Benchmarks/` are globbed at configure time by
  `Scripts/Meson/MesonRGlobSourceFiles.py`; explicit extras come from `Extra*Sources` keys.
- A default `main` is appended from `Scripts/Meson/TestRunner.cpp` /
  `Scripts/Meson/BenchRunner.cpp` unless `Tests/Main.cpp`, `Tests/TestMain.cpp`,
  `Benchmarks/Main.cpp` or `Benchmarks/BenchmarkMain.cpp` exists
  (`Tests:46-51`; `Benchmarks:44-49`).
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
  declared `depends`. No in-tree module sets it today: it is an extension
  point.
- `BenchmarkTestDependency : true` makes a benchmark link the test dependency
  (`Renderer:28`): needed when it exercises private/static implementation
  objects rather than the exported shared library.
- Failure exit code is **84**, never 1: tests (`Scripts/Meson/TestRunner.cpp:32`,
  `rules/testing.md:34-35`) and benchmarks (`Scripts/Meson/BenchRunner.cpp:39`,
  `AGENTS.md:94`).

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
   in the consumer (`RHIOpenGL:34-52`, `Renderer:20-21`). Because module files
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
   `RHI`/`RHIOpenGL`): it feeds the module and its tests, never
   `declare_dependency()`.
6. **Change a module's `Type`**: edit only its `meson.build` `Type` key, then
   check consumers of the module's `declare_dependency()`: switching to/from
   `SharedLibrary` changes symbol visibility and export-header generation.
7. **Add a new module**: follow `commands/new-module.md` first; this page
   supplies the full key table for step 3 of that command.

## 9. Pitfalls / anti-patterns

- Never edit generated files under `Build/`, `Build-Release/` or `Build-TSAN/`;
  reconfigure instead (`rules/build.md:50-55`).
- Never create a target outside the module passes: it loses `ALL_WARNINGS`
  including `-Werror` (`rules/build.md:118-121`).
- Do not put args on the `shared_library()` wrapper; they belong on the
  implementation `static_library()` (`Private:348-366`).
- Never hardcode a relative path such as `'../Examples'`; declare `SourceDir`
  with `meson.current_source_dir()` and let `Source:35,41` derive `SourceDirRel`.
- `Type` has two different defaults: machinery `StaticLibrary` vs scaffold
  `SharedLibrary` (`NewModule.py:24`). Always set it explicitly.
- Shared-module tests need `ModuleTestDependency` / `link_whole`; benchmarks
  need `BenchmarkTestDependency : true` if they link implementation objects.
- Benchmarks use `timeout : 0`; do not "fix" it to 30 s. Tests default to `TestTimeout` (120 s).
- `-Og` at `optimization : 0` and `b_ndebug=if-release` are deliberate: do
  not remove them as "debug leftovers".
- `enable_lto` is declared but unwired; do not treat it as a working knob.
- Missing `Depends` entries and unknown `Type` values are configure-time
  errors, not warnings (`Private:93,415-416`).
- Reconfigure after every source add/delete/rename: `MesonRGlobSourceFiles.py`
  runs at configure time.

## 10. Verification checklist

- [ ] Source modules listed in `ModuleNames` in dependency order; external
      modules loaded by the root `subdir()` before `Source/`.
- [ ] Every module produces `ModuleDefinition` and sets `SourceDir` to
      `meson.current_source_dir()`; games use `LumenGameDefinition`, and every
      key is checked against `KnownModuleKeys`. `SourceDirRel` is never hardcoded.
- [ ] Every optional key uses `.get(key, default)` in the consumer.
- [ ] `Depends` names resolve to earlier modules; external packages exist in
      both `Scripts/Linux/Nix/deps.nix` and `dependency()`.
- [ ] `Type` set explicitly; export header and `<NAME>_EXPORT` used for
      `SharedLibrary`.
- [ ] Reconfigure after any `meson.build` or source change: choose the
      reconfigure route per `rules/build.md:76-82`.
- [ ] Every configured build tree compiles (`rules/build.md:26-32`).
- [ ] Relevant suites pass (`rules/testing.md:34-35`); failures report exit 84.
