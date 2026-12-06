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
(`AGENTS.md:10-11`); repository paths under `Source/`, `Scripts/` and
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
  └─ subdir('Source/')
       ├─ subdir('Meson/')          helpers: ALL_WARNINGS, FileSystem, OSName,
       │                            SourceRoot, GlobalModules, GlobalTestModules,
       │                            PublicIncludes, ModuleDefinitions
       ├─ foreach ModuleName : ModuleNames
       │     if FileSystem.is_file(ModuleName / 'meson.build')
       │       subdir(ModuleName)   module declares ModuleDefinition
       │     endif
       └─ subdir('Meson/Public')    pass 1: include dirs
          subdir('Meson/Private')   pass 2: targets + dependencies
          subdir('Meson/Tests')     pass 3: test() targets
           subdir('Meson/Benchmarks') pass 4: benchmark() targets
```

`subdir` order is load-bearing: the helper globals must exist before a module
file is read, and target passes must run after every `ModuleDefinition` has
been collected (`Source/meson.build:6,36-39`).

Stage files use a `#{ … #}` header with `Reads :` / `Writes :` lines, e.g.
`Source/Meson/Private/meson.build:1-9`. Keep it accurate when editing. Two
current headers are slightly off — trust the code, not the header:

| Stage | Header | Reality |
| --- | --- | --- |
| `Source/Meson/Tests/meson.build:5` | lists `GlobalModules` as read | only `GlobalTestModules` is read (`:64`) |
| `Source/Meson/Benchmarks/meson.build:4` | omits `GlobalTestModules` | it is read at `:65-69` when `BenchmarkTestDependency` is true |

## 2. The `ModuleDefinition` contract

Every `Source/<Module>/meson.build` must end by defining a dictionary named
exactly `ModuleDefinition`; `Source/meson.build:32` copies it and injects
`SourceDirRel`. A module that defines no such variable breaks the loop.

| Key | Read by | Effect | Default | Real example |
| --- | --- | --- | --- | --- |
| `Name` | `Public:10`, `Private:13`, `Tests:15`, `Benchmarks:15` | Key in `PublicIncludes` / `GlobalModules` / `GlobalTestModules`; target name `<Name>`, `<Name>Tests`, `<Name>Benchmarks`; suite name; export macro prefix | **mandatory** (no default; read via `.get('Name')`) | `Core:22` `'Core'` |
| `Type` | `Private:14` | Chooses one of three topologies (§3); unknown value → `error()` at `Private:269` | machinery: `'StaticLibrary'`; **scaffold: `'SharedLibrary'`** (`Scripts/Tools/NewModule.py:24`) | `Launch:16` `'SharedLibrary'` |
| `SourceDir` | **never read** | Inert — every module still declares it, but no `.get('SourceDir')` exists | n/a | `Core:24` |
| `SourceDirRel` | injected at `Source/meson.build:32`; read `Public:11`, `Private:15`, `Tests:16`, `Benchmarks:16` | Relative module dir under `SourceRoot`; stage files resolve it with `SourceRoot / <dir>` and compute includes via `FileSystem.relative_to`, so modules outside the engine tree work too | injected automatically | `Source/meson.build:32` |
| `Private` | `Private:19,24`; `Tests:19,50`; `Benchmarks:20,51` | Implementation dir: globbed sources + private include dir | `'Private'` | `Core:25` |
| `Public` | `Public:12` only | Public include dir exposed through `PublicIncludes` | `'Public'` | `Core:26` |
| `Tests` | `Tests:20,51` | Test source dir + custom-main detection | `'Tests'` | `RHI:53` |
| `Benchmarks` | `Benchmarks:21,52` | Benchmark source dir + custom-main detection | `'Benchmarks'` | `Scene:13` |
| `PrivateDepends` | `Private:103-107`; `Benchmarks:17` | Compiled/linked into the module and its tests/benchmarks, but excluded from `declare_dependency()` — clients cannot see the dep | `[]` | `Renderer:15` `['RHI','RHIOpenGL']` |
| `Depends` | `Private:16,91-95`; `Benchmarks:17,72-73` | Internal module deps resolved from `GlobalModules`; missing dep → `error()` at `Private:93`; also guards benchmark Core auto-link | `[]` | `RHI:54` `['Core','Maths']` |
| `ExternalDeps` | `Private:115-116` | Appended to `ResolvedDependencies` (pkg-config / `dependency()` objects) | `[]` | `AppCore:9,20` (`sdl3`, `required : true`); `RHIOpenGL:9-32`; `RHIVulkan:7-11,21` |
| `ExtraTestSources` | `Tests:40` | Adds `files()` objects to discovered test sources | `[]` | `RHIOpenGL:34-50`; `Renderer:16` |
| `ExtraTestIncludeDirectories` | `Tests:62` | Adds `include_directories()` objects to the test target | `[]` | `RHIOpenGL:52`; `Renderer:17` |
| `ExtraTestDependencies` | `Tests:65` | Appends deps after the module's test dep (linked into the test binary) | `[]` | none in-tree — extension point |
| `TestBuildDepends` | `Tests:68-78` → `depends:` at `:98` | Build-only target names passed to `test(depends:)`: built before the test runs, never linked | `[]` | `Launch:24` `['TestPlugin']` (fixture loaded by path at runtime) |
| `TestEnvironment` | `Tests:66` → `env:` at `:97` | `KEY=VALUE` strings for `test()` | `[]` | `Launch:23` (`LUMEN_TEST_PLUGIN_PATH=`), `RHIVulkan:22-24`, `RHIOpenGL:53-55` (`LSAN_OPTIONS=suppressions=` + `meson.current_source_dir() / 'lsan.supp'`) |
| `ExtraBenchmarkSources` | `Benchmarks:41` | Adds sources to discovered benchmark sources | `[]` | `Renderer:18` |
| `ExtraBenchmarkIncludeDirectories` | `Benchmarks:63` | Adds include dirs to the benchmark target | `[]` | `Renderer:20` |
| `ExtraBenchmarkDependencies` | `Benchmarks:70` | Appends deps after the chosen module/test dep | `[]` | none in-tree — extension point |
| `TestsExcludeFiles` | `Private:8,49-85` | Removes named sources from discovered test targets; bad entries fail at configure time | `[]` | `Launch:22` `['Main.cpp']` |
| `BenchmarkTestDependency` | `Benchmarks:65` | `true` → link `GlobalTestModules` (implementation objects) instead of `GlobalModules` (shared lib) | `false` | `Renderer:21` `true` |
| `ExtraCppArgs` | `Private:118` | Appended to `ALL_WARNINGS` for the module's compile args (defines, extra flags) | `[]` | parent-project game modules passing `-D` defines |

Globals the machinery supplies, not definition keys:

| Symbol | Defined at | Used by |
| --- | --- | --- |
| `FileSystem = import('fs')` | `Meson:37` | `Source:30`, `Public:18`, `Private:27,33,64`, `Tests:24,43-44,59`, `Benchmarks:25,44-45,60` |
| `OSName = host_machine.system()` | `Meson:38` | `AppCore:8` |
| `SourceRoot = meson.project_source_root() / 'Source'` | `Meson:52` | `Private:18`, `Tests:18`, `Benchmarks:19` |
| `ALL_WARNINGS` | `Meson:6-29,33-34` | all module targets via `CompileArguments`; `Tests:80,87-88`; `Benchmarks:77,84-85` |
| `ModuleDefinitions` | `Meson:54`, filled `Source:32` | all four stage files |
| `PublicIncludes` | `Meson:47`, filled `Public:22` | `Private:21`, `Tests:56`, `Benchmarks:57` |
| `GlobalModules` | `Meson:43`, filled `Private:276` | `Private:92,104`; `Benchmarks:68,72,74` |
| `GlobalTestModules` | `Meson:44`, filled `Private:277` | `Tests:64`; `Benchmarks:66` |
| `GlobalModuleTargets` | `Meson:46`, filled `Private:278` | `Tests:71-77` (resolves `TestBuildDepends` for `test(depends:)`) |
| `RuntimeLibraries` | `Meson:50`, filled `Private:222` | no in-tree consumer (the former example DLL-staging step is gone) |

`ALL_WARNINGS` is the single source of warning flags (`-Werror`,
`-Wconversion`, `-Wsign-conversion`, `-Wold-style-cast`, `-Wshadow`,
`-Wdouble-promotion`, `-fvisibility=hidden`, …) and `-Og` is appended when
`get_option('optimization') == '0'` (`Meson:33-34`). Any target built outside
the module system receives none of it (`rules/build.md:113-114`).

## 3. Registration contract

1. `ModuleNames` is an ordered list: `Source/meson.build:8-15` (`Core`,
   `Maths`, `RHI`, then `RHIOpenGL` — backends precede `Renderer` on every
   host), followed by `:17-25` (`Scene`, `Renderer`, `AppCore`, `Launch`,
   `Runtime`, `TestPlugin`). `RHIVulkan` is commented out at `:24` and is
   not compiled.
2. A module is compiled **only if** its name is in `ModuleNames` **and**
   `Source/<Name>/meson.build` exists — the `FileSystem.is_file` gate at
   `Source/meson.build:30`.
3. Dependency order *is* `ModuleNames` order: `GlobalModules` is filled only
   after a module's targets exist (`Private:276`), and `Depends` resolution
   fails with `error()` if a dependency has not been built yet
   (`Private:91-95`). Do not move a module earlier to "make it build".
4. `ModuleDefinitions += [ModuleDefinition + { 'SourceDirRel' : ModuleName }]`
   (`Source:32`) merges a copy — never mutate the original dictionary.
5. Source discovery runs at **configure time** through
   `Scripts/Meson/MesonRGlobSourceFiles.py` (`Private:34`, `Tests:25`,
   `Benchmarks:26`): after adding, deleting or renaming any `.cpp`/`.c`,
   reconfigure (prefer `Scripts/Tools/BuildMeson.ps1` / `Scripts/Tools/BuildMeson.bash`; see
   `rules/build.md:73-75` for a fresh tree).
6. Compile ≠ boot: being in `ModuleNames` does not register a runtime engine
   module — that is done with `LUMEN_REGISTER_MODULE` and `FModuleManager`
   (`modules/Launch.md:9-12`; `commands/new-module.md:30-34`).
7. New module names must not collide with PR scope tags (`commands/new-module.md:36-39`).

## 4. The three legal `Type` values

All target construction is in `Source/Meson/Private/meson.build`.

### `Executable` (`Private:120-180`)

- With `Private/Main.cpp`: `Main.cpp` goes into the executable; every other
  discovered source goes into a `static_library(<Name>Lib, …)` linked with
  `link_with :` (`:143-166`). Without `Main.cpp`: all sources go straight into
  one `executable()` (`:168`).
- Shared kwargs: `include_directories`, `dependencies`, `cpp_args`, `c_args`
  (`ALL_WARNINGS`); `install : true` on the executable, `false` on the helper
  library.
- `ModuleDependency` links the helper library (or just includes+deps when
  there is none, `:176-179`); `ModuleTestDependency = ModuleDependency`
  (`:272-274`).
- No in-tree module selects `Executable` today: `Launch` is a `SharedLibrary`
  whose `TestsExcludeFiles : ['Main.cpp']` keeps `Main.cpp` out of test targets.

### `SharedLibrary` (`Private:182-251`)

- `configuration_data()` sets `MODULE` to `ModuleName.to_upper()` (`:184`);
  `configure_file()` renders `Scripts/Meson/ExportTemplate.hpp.inl` into
  `<Module>Export.hpp` (`:186`). The generated header lands in the build tree
  (`Build/Source/Meson/Private/`) and is exposed through
  `include_directories('.')` on both public and private include lists
  (`:192-194`). Public classes must include it and use `<NAME>_EXPORT`.
- `BuildDefines = ['-D' + ModuleName.to_upper() + '_BUILD_SHARED']` (`:195`).
- `static_library(<Name>Implementation, PrivateSources, …, pic : true,
  install : false)` (`:201`) carries the sources, include dirs, dependencies
  and `ALL_WARNINGS + BuildDefines`; `shared_library(<Name>, link_whole :
  ModuleImplementation, …)` (`:210`) is only a wrapper — putting args on the
  wrapper instead is a no-op.
- `ModuleDependency` links the shared library (`:225`); `ModuleTestDependency`
  uses `link_whole : ModuleImplementation` so tests reuse the same objects
  without exporting new symbols (`:230-234`, `:246-250`). `TestsExcludeFiles`
  switches it to a separate `ModuleTestImplementation` (`:236-251`).
- `ExportTemplate.hpp.inl:8-13` has a `_USE_SHARED` / dllimport branch, but no
  code in this repo defines `_USE_SHARED`.
- On Windows (`OSName == 'windows'`) the wrapper is appended to
  `RuntimeLibraries` (`:221-223`); on other hosts this is disabled. The list
  currently has no in-tree consumer.
- Example: `Core:23`, `Launch:16`.

### `StaticLibrary` (`Private:253-271`)

- Single `static_library(<Name>, PrivateSources, …, install : true)` (`:254`),
  no generated export header, no `_BUILD_SHARED` define.
- `ModuleDependency` links it (`:262`); `ModuleTestDependency = ModuleDependency`
  (`:272-274`). No in-tree module selects this explicitly — it is the
  machinery's `.get()` fallback.

Any other string triggers `error('Unknown module type: …')` (`Private:269`).

## 5. Declarative builtins inventory

### Project, options, control flow

| Construct | Evidence | Notes |
| --- | --- | --- |
| `project()` | `meson.build:6-18` | `'Lumen'`, `'cpp'`, `'c'`; `default_options`; `meson_version : '>=1.10'`. The version comes from `Scripts/Linux/Nix/package.nix:8` reading `VERSION.md` |
| `add_project_arguments('-freflection', language : 'cpp')` | `meson.build:21` | project-wide; tooling strips it (`.clangd`) |
| `option()` | `meson.options:6-8` | `enable_testing`, `enable_benchmarking`, `enable_lto` |
| `get_option()` | `Meson:33` (`optimization`), `Tests:10`, `Benchmarks:10`, `Private:199` (`bindir`) | four options are consumed |
| `subdir()` / `subdir_done()` | `meson.build:22`; `Source:6,36-39`; `Tests:10`, `Benchmarks:10` | `subdir_done()` is the option-off early exit |
| `foreach` / `endforeach` | `Source:29-34`; `Public:9-23`; `Private:12-279` (+ inner `:34,91,103`); `Tests:14-101` (+ inner `:25,70`); `Benchmarks:14-92`; `RHIOpenGL:10-15` | — |
| `if` / `elif` / `else` / `endif` | `Source:30,33`; `Meson:33-34`; `Private:24-41,49,55,65,81,92,104,120,138,143,182,221,236,253,268,272`; `Tests:10-12,24-38,59-61,71-76`; `Benchmarks:10-12,25-39,60-62`; `AppCore:8-10`; `RHIVulkan:9-11` | `elif` only in the type dispatch |
| `error()` | `Private:93` (bad `Depends`), `Private:269` (bad `Type`) | fail at configure time, not later |
| `host_machine.system()` | cached as `OSName` at `Meson:38` | platform-specific deps/staging; not used to gate `ModuleNames` |

### Values and operators

| Construct | Evidence | Notes |
| --- | --- | --- |
| dict literals | every module file, e.g. `Core:21-30` | the `ModuleDefinition` variable |
| dict `+` | `Source:32` | `ModuleDefinition + { 'SourceDirRel' : ModuleName }` |
| `.get(key, default)` | `Public:10-12`; `Private:13-19,49`; `Tests:15-20,50-51,62,65-66,70`; `Benchmarks:15-21,51-52,63,65-70` | always supply a default for optional keys |
| `.has_key()` | `Private:92,104`, `Benchmarks:71` | dependency validation / Core auto-link guard |
| `.contains()` | `Private:75`, `Benchmarks:73` | `not ModuleDependencies.contains('Core')` |
| `.length()` | `Private:138,143` | gates target creation |
| list/scalar `+=` | `Source:17,32`; `Meson:34`; `Private:28,44,70,76,98,110,115-116,128,132,193-194,222,276-278`; `Tests:35,40,47,57,60,62,65,77`; `Benchmarks:36,41,48,58,61,63,70,74`; `RHIOpenGL:13`; `RHIVulkan:10`; `AppCore:9` | scalar appends one element |
| `/` string path join | `Source:30`; `Meson:52`; `Private:18,19,63,121,187`; `Tests:18-20,43-44,47`; `Benchmarks:19-21,44-45,48`; `RHIVulkan:23`; `RHIOpenGL:54` | works on relative and absolute strings |
| `.format()` | `Public:14`; `Private:25,38,57,67,83,95,107,188,269`; `Tests:29,53,54,74,93`; `Benchmarks:30,54,55,80,90` | `@0@` placeholders |
| `.to_upper()` | `Private:184,195` | export macro prefix |
| `.strip()` | `Private:41`; `Tests:32`; `Benchmarks:33` | cleans `run_command().stdout()` |
| `.split('\n')` | `Private:41`; `Tests:32`; `Benchmarks:33` | turns the globber output into a list |
| backslash continuation | `Tests:43-44`; `Benchmarks:44-45,72-73` | put `or` / `and` at the start of the continued line |
| `#{ … #}` header comment | `meson.build:1-4`; `Private:1-7`; `Tests:1-7`; `Benchmarks:1-6` | stage files add `Reads:` / `Writes:` |

### Filesystem, discovery, targets

| Construct | Evidence | Notes |
| --- | --- | --- |
| `import('fs')`, `is_file()`, `is_dir()` | `Meson:37`; `Source:30`; `Public:18`; `Private:27,33,64`; `Tests:24,43-44,59`; `Benchmarks:25,44-45,60` | guards for optional dirs/files |
| `run_command(PythonInterpreter, SourceGlobber, path, check : false)` | `Private:34`; `Tests:25`; `Benchmarks:26` (`Scripts/Meson/MesonRGlobSourceFiles.py`) | configure-time discovery; `check : false` is deliberate |
| `files()` | `Private:44`; `Tests:35`; `Benchmarks:36`; `RHI:6-22,26-45` | wraps discovered paths and extra sources |
| `include_directories()` | `Public:19`; `Private:28,192-194`; `Tests:57,60`; `Benchmarks:58,61`; `RHI:23-24` | relative `'../../…'` and absolute paths |
| `dependency(name, required : true/false)` + `.found()` | `AppCore:9` (`sdl3`, required); `RHIVulkan:7-11`; `RHIOpenGL:10-15` | opportunistic pattern: guard `.found()` before appending; declare the package in `Scripts/Linux/Nix/deps.nix` too (`skills/nix-workflow.md`) |
| `declare_dependency()` | `Private:162,176,225,230,246,262` | kwargs: `include_directories`, `link_with` or `link_whole`, `dependencies` |
| `static_library()` | `Private:144,201,237,254` | `include_directories`, `dependencies`, `cpp_args`, `c_args`, `pic`, `install` |
| `shared_library()` | `Private:210` | `link_whole`, `dependencies`, `install` |
| `executable()` | `Private:153,168`; `Tests:82-90`; `Benchmarks:79-87` | `link_with`, `install`, `build_by_default : false` for tests/benchmarks |
| `configuration_data()` + `.set()` | `Private:183-184` | `MODULE` → uppercase name |
| `configure_file()` | `Private:186-190` | `input : Scripts/Meson/ExportTemplate.hpp.inl`, `output : '@0@Export.hpp'.format(...)` |
| `test()` | `Tests:92-99` | `workdir : meson.project_source_root()`, `suite : ModuleName`, `env : TestEnvironment`, `depends : TestBuildDepends`; default 30 s timeout |
| `benchmark()` | `Benchmarks:89-95` | same kwargs plus `timeout : 0` (`:89`) — long benchmarks otherwise kill whole suites |
| `meson.current_source_dir()` | module files at line 9; `RHIVulkan:23`; `RHIOpenGL:54` | module paths and LSAN suppression paths |
| `meson.project_source_root()` | `Meson:52`; `Private:187`; `Tests:47,95`; `Benchmarks:48,92` | shared tools/headers and test workdir |

## 6. Options and conditionals

| Mechanism | Evidence | Effect |
| --- | --- | --- |
| `get_option('optimization') == '0'` | `Meson:33-35` | appends `-Og` to `ALL_WARNINGS` so glibc `_FORTIFY_SOURCE` stays quiet |
| unconditional backend registration | `Source:8-15` | `RHIOpenGL` is in the first `ModuleNames` list on every host |
| `OSName == 'linux'` | `AppCore:6-10` | adds `dependency('sdl3', required : true)` |
| `dependency(..., required : false)` + `.found()` | `RHIOpenGL:10-15`; `RHIVulkan:6-11` | optional backends; flags only when pkg-config finds them |
| `get_option('enable_testing')` | `Tests:10-12` | `subdir_done()` when false |
| `get_option('enable_benchmarking')` | `Benchmarks:10-12` | `subdir_done()` when false; `Scripts/Tools/BuildMeson.ps1:55,61` enables it for release only |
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
  linking them. Essential for fixtures loaded by path (e.g. `TestPlugin` in
  `LaunchTests`) because `meson test --suite` rebuilds only the selected test
  binary and its declared `depends`.
- `BenchmarkTestDependency : true` makes a benchmark link the test dependency
  (`Renderer:21`) — needed when it exercises private/static implementation
  objects rather than the exported shared library.
- Failure exit code is **84**, never 1 — tests (`Scripts/Meson/TestRunner.cpp:32`,
  `rules/testing.md:32-33`) and benchmarks (`Scripts/Meson/BenchRunner.cpp:39`,
  `AGENTS.md:77`).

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
   `meson test --suite` builds it before the test (`Launch:23-24`).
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
  including `-Werror` (`rules/build.md:113-114`).
- Do not put args on the `shared_library()` wrapper; they belong on the
  implementation `static_library()` (`Private:201-209`).
- `'SourceDir'` is inert; rely on the injected `SourceDirRel`.
- `Type` has two different defaults: machinery `StaticLibrary` vs scaffold
  `SharedLibrary` (`NewModule.py:24`). Always set it explicitly.
- Shared-module tests need `ModuleTestDependency` / `link_whole`; benchmarks
  need `BenchmarkTestDependency : true` if they link implementation objects.
- Benchmarks use `timeout : 0`; do not "fix" it to 30 s. Tests keep the default.
- `-Og` at `optimization : 0` and `b_ndebug=if-release` are deliberate — do
  not remove them as "debug leftovers".
- `enable_lto` is declared but unwired; do not treat it as a working knob.
- Missing `Depends` entries and unknown `Type` values are configure-time
  errors, not warnings (`Private:93,269`).
- Reconfigure after every source add/delete/rename: `MesonRGlobSourceFiles.py`
  runs at configure time.

## 10. Verification checklist

- [ ] Module listed in `ModuleNames` in dependency order, with a
      `meson.build` present.
- [ ] Every optional key uses `.get(key, default)` in the consumer; no
      reliance on `SourceDir`.
- [ ] `Depends` names resolve to earlier modules; external packages exist in
      both `Scripts/Linux/Nix/deps.nix` and `dependency()`.
- [ ] `Type` set explicitly; export header and `<NAME>_EXPORT` used for
      `SharedLibrary`.
- [ ] Reconfigure after any `meson.build` or source change — choose the
      reconfigure route per `rules/build.md:73-75`.
- [ ] Every configured build tree compiles (`rules/build.md:26-32`).
- [ ] Relevant suites pass (`rules/testing.md:32-33`); failures report exit 84.
