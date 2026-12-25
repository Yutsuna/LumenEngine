# Module: ShaderCompiler

- **Type:** shared library (`Source/ShaderCompiler/meson.build`), depends on
  `Core` and `Renderer`. No RHI or backend dependency; no `PrivateDepends`.
- **Status:** built. Listed after `Renderer` in `ModuleNames` (`Source/meson.build`).

## Role

One module with an internal layering by dependency direction, not by size:

- `Parser/`: source loading/emission, virtual-file `#include` expansion and a
  deterministic `#define` prelude, line mapping, GLSL binding and std140
  uniform-block reflection.
- `Cache/`: bounded, content-addressed in-memory cache.
- `Backends/`: GLSL-source backend (the real compile stays in the driver).
- `Program/`: declarative named programs mapped to neutral Renderer pipelines.
- `Jobs/` is deliberately absent: with one consumer and a source backend,
  asynchronous compilation would only move text concatenation to workers.

The module is testable without a GPU for everything except `Program/`, whose
assembler consumes `IRenderFeatureHost`.

## Boundary contract

- `Public/ShaderCompiler/` exposes neutral values: `EShaderLanguage`,
  `EShaderIssueCode`, `FShaderDiagnostic`, `FShaderCompileInput`,
  `FShaderCompileOutput`, `FShaderProgramDesc`, `FShaderProgramLibrary`, the
  `TExpected` aliases, the injectable `IShaderCompilerBackend` and the concrete
  `FShaderCompileCache` alias of Core's `TCache`; filesystem injection uses Core's
  `Filesystem::IFileSystem`. Renderer types are used
  directly (`ERenderShaderStage`, `ERenderShaderFormat`,
  `ERenderBindingType`): there is no duplicate enum or glue translation.
- `FShaderCompiler` is synchronous and PIMPL-based. `FShaderProgramLibrary` is
  also PIMPL-based and owns the `FShaderCompiler` instance.
- `FShaderProgramLoader` is the same mold for CPU-side loading: PIMPL, owns one
  `FShaderCompiler` (cache lives with the loader), configured once with
  `FShaderProgramLoaderConfig` (compiler services, shared environment, ordered
  `SearchRoots`). The description's `TargetFormat` is ignored by the loader
  (pipeline creation only). `LoadShaderSet` is generic (any `LumenForward` size);
  `LoadForwardPassShaderSet` additionally runs `ValidateForwardShaderProgram`
  (entry points, `LumenForward`/`Frame`/binding 0 identity, View/Projection/World
  at offsets 0/64/128 in one block, at least the renderer's
  `FRenderShaderSet::ForwardPassInlineConstantBytes`, attributes exactly
  location 0/1 `vec3`, fragment inputs matched by vertex outputs): the size
  constant and layout live in Renderer, the loader only consumes them. Source files
  resolve by `<Name>.vert/.frag` convention under the roots (explicit file fields
  win), roots also append to each input's include directories, and loaded sets
  register by name (`FindShaderSet` / `FindDependencies`, deduplicated) only on
  full success. Owner-thread only: the compiler cache is thread-safe, the
  registry is not.
- `LoadDirectoryProgram` compiles a plain graphics program from a declarative
  `FDirectoryProgramDesc` (`Name`, `ProgramsDirectory`, `EntryPoint`, optional inline-block
  contract `InlineBlockName`/`InlineBlockInstance`/`InlineBlockBinding`/`InlineBlockSize` = minimum
  bytes, plus include directories, defines and virtual includes). The directory (direct path, else
  under a search root) is scanned for stage files and the program must hold exactly one vertex and
  one pixel stage, classified by compiled stage, never by file name. `ValidateDirectoryShaderProgram`
  checks entry points and, when `InlineBlockName` is set, that both stages declare the block with the
  contracted instance/binding/size and equal sizes; `ReconcileProgramOutputs` then builds the
  `FRenderShaderSet`. The result registers under `FindShaderSet` / `FindDependencies` like any
  generic program. The scan, the per-stage compile (`CompileStages`), the graphics-set registration
  (`RegisterGraphicsSet`, shared with `LoadProgram`) are the single implementation every loader uses.
  Directory enumeration and existence checks go through the injected `IFileSystem`, so tests run on
  `FMemoryFileSystem`.
- `LoadRasterShaderSet` compiles every program of Renderer's `ERenderRasterProgram` from one directory
  (`FRasterProgramDesc`, default `Lumen/Raster/Programs`). A stage declares the program it belongs to with
  `#pragma lumen_program <Name>` (the enumerator), one line each, so a stage such as the fullscreen vertex stage may
  serve several. Every program needs exactly one vertex and one pixel stage; a stage without a program, an unknown
  name, a repeated or absent program and a compute stage are errors that name the cause.
  `ValidateRasterShaderProgram` checks entry points, the `LumenRasterFrame` block (instance `Frame`, binding 0, exact
  size; a stage that reads nothing declares none, at least one declares it), sampler units, the absence of storage
  images and buffers and the vertex attribute count against `FRenderRasterShaderSet::ProgramContracts`. The set
  registers under `FindRasterShaderSet` with merged `FindDependencies`, only when every program is valid. Roles of
  both directory-scanned sets are matched to enumerators by reflection: no name list is written by hand.
- `ShaderStageContract` (private) holds the checks the four validators (forward, directory, raster, path tracing) share:
  `ValidateStageEntryPoint`, `ValidateStageInlineBlock` (name, instance, binding, minimum size) and `ValidateStageSlots`.
  Each takes the `FShaderProgramSubject` the message opens with (`Raster shader program 'Taa': ...`), so every refusal names its
  program and its stage. A new kind of program uses these and adds only what is its own.
- `LoadPathTracingShaderSet` compiles the engine's path tracing program (fullscreen vertex, present pixel and one
  compute stage per `EPathTracingKernel`) from a declarative `FPathTracingProgramDesc`: stages are scanned under
  `ProgramsDirectory` and classified by compiled stage and, for compute, by the kernel they declare with
  `#pragma lumen_kernel <Name>`: no shader filename in consumer C++. An unknown, missing or repeated kernel is an error
  that names it. The defaults of `FPathTracingProgramDesc` and `FRasterProgramDesc` are the programs the engine packages,
  so `LoadPathTracingShaderSet()` and `LoadRasterShaderSet()` take no argument; the description of a test changes the
  directory. Sizes and counts are not fields: they are the constants of Renderer's contract. Each stage is compiled through `FShaderCompiler` (include expansion, define
  prelude, reflection), then `ValidatePathTracingShaderProgram` pins the contract against Renderer's public constants
  (`FRenderPathTracingShaderSet`: entry points, one shared inline block named `LumenPathTracingFrame` instanced
  `Frame` at binding 0 sized at least `ExpectedInlineConstantBytes`, `ExpectedSceneBufferCount` storage buffers in the
  kernels that trace rays and none in the others, samplers and storage images inside the units of the target layout).
  The result is a compiled `FRenderPathTracingShaderSet` (bytecode, format, inline size, sorted scene-buffer slots);
  Renderer consumes it as data
  and never loads GLSL itself. Registered under `FindPathTracingShaderSet` with
  merged `FindDependencies`.
- The engine forward header `<Lumen/Forward.glsl>` belongs to the `Shaders`
  module, not to this one: consumers either add `Source/Shaders/Public` to the
  loader search roots (in-repo) or register the packaged `Forward.glsl` text
  under that virtual name (installed games). See `modules/Shaders.md`;
  `ForwardShaderContractTests.cpp` pins the header against the real example
  program.
- The preprocessor expands `#include` only; `#if`, functional macros and token
  pasting stay in the GLSL driver. Defines are injected as a sorted `#define`
  prelude after `#version`. A commented-out `#include` is ignored.
- `#line` uses core GLSL syntax `#line <n> <source-string-id>`;
  `FShaderPreprocessOutput::SourceStringTable` decodes ids back to virtual
  paths when an info-log is parsed.
- Reflection recognises `layout(binding = N) uniform [precision] sampler2D Name;`, storage images
  (`layout(binding = N, format) [access] uniform image2D Name;`)
  and the block named `LumenForward` (named constant in `ShaderUniformBlock.cpp`). Its
  std140 size (aligned to 16) becomes `FShaderResourceTable::InlineConstantBytes`, and
  its instance identifier and layout binding are recorded next to the size
  (`InlineBlockName`/`InlineBlockInstance`/`InlineBlockBinding`).
- Stage-interface reflection records located `layout(location = N) in|out`
  declarations per stage (`FShaderCompileOutput::Inputs`/`Outputs`, duplicates rejected;
  multi-declarator and array interface declarations are rejected outright)
  plus `bHasEntryPoint` for a `void main (` header. Unlocated varyings are not recorded.
  Object-like `#define NAME <decimal>` values in the preprocessed source resolve
  macro-named `binding`/`location` slots (the engine header names its attribute
  locations that way).
  Layout keys are matched as whole identifiers, and all offset/size arithmetic is checked.
  Unsupported types/structs and malformed arrays fail with `ReflectionFailed`;
  supported scalars, vectors, `mat2/3/4` and 1-D arrays get their real std140
  size. A sampler with no binding is an error in `StrictMode`, otherwise a
  located warning and **no** registration (two such samplers must never merge
  at slot 0). `#if`/`#ifdef` are still evaluated by the driver, not by the
  reflector; it emits a warning when conditional directives are present.
- No module-local filesystem: `FShaderCompilerConfig::FileSystem` is a
  `TSharedPtr<Filesystem::IFileSystem>` and defaults to
  `Filesystem::GetDefaultFileSystem()`. Search-root resolution is Core's
  `Filesystem::ResolveExistingPath` and reads go through the injectable
  `FFile::ReadAllText(IFileSystem&, FPath)` overload. Core supplies
  `Filesystem::FMemoryFileSystem` for virtual files and tests; the module owns
  neither a filesystem implementation nor a path resolver.
- The loaded file carries a resolved path: it (not the written include name)
  keys the include stack, `IncludeMap`, `SourceStringTable`, `Dependencies` and
  nested include resolution. Root and included paths are both reported in
  `Dependencies` for hot reload. `ResolveExistingPath` tries the parent
  directory, then `FShaderCompileInput::IncludeDirectories`, then the literal
  path last so a file in the working directory cannot shadow a rooted shader.
  There is no name-based deduplication: the driver evaluates include guards,
  and cycle detection uses only the resolved-path stack.
- `#line` directives are complete: the prelude is source string 0, the root
  emits `#line 1 <RootId>`, a removed `#version` emits a blank line, and the
  parent's line is restored after each include. Diagnostics carry the original
  file/line decoded through `SourceStringTable`.
- Cache keys use only `Lumen::FHash::{StringHash, HashCombine}` from Core and
  cover the preprocessed source plus backend/stage/entry/flags: the define
  prelude and includes are already inside that source. `FShaderCompileCache`
  directly aliases Core's bounded `TCache`; the cache is an extension point:
  with the source backend it saves only reflection and one copy, so its benefit
  appears with a heavier backend. `CacheHits`/`CacheMisses` are cumulative
  counters in `GetAggregateStats()`, not a sticky output flag.
- Outputs are immutable `TSharedPtr<const FShaderCompileOutput>`, so cache hits
  and consumers never copy bytecode, maps or strings. `ContentHash` remains the
  backend's hash of the compiled source; `KeepPreprocessed` attaches the
  preprocessed output to the result instead of mutating compiler state.
- Program assembly merges vertex/pixel bindings by slot (both stages ⇒
  `ERenderShaderStage::AllGraphics`), sorts slots and requires them to be
  contiguous in one O(N) pass. It reconciles vertex/pixel constant blocks
  (equal when both non-zero) and fills the binding layout descriptor from the
  merged bindings (slot/type/stages). A program with sampler bindings gets a
  binding set (`FindBindingSet`); a sampler-less program creates neither layout
  nor set and declares none in its pipeline layout, so clients cannot obtain a
  layout divergent from the assembled pipeline. `FindSampler` is
  intentionally absent. `Initialize` accepts an `FShaderCompilerConfig` for
  filesystem/backend/cache injection.
- Error reporting contract: no ShaderCompiler failure is silently dropped.
  Fallible APIs return `TExpected<…, FShaderCompileError>` (or
  `FRenderExtensionExpected` at the program-library boundary) and every site
  propagates through the `LUMEN_*` macros; there are no bare discards and no
  empty messages. Runtime's Shader provider is the production loader owner;
  errors propagate through `Shader.Load` and material creation to its caller.
  `ConvertError` to `FRenderExtensionError` is lossless: the issue code maps
  exhaustively onto the closest extension category and the located
  diagnostics are folded into the message, which C9 then forwards to
  `FRendererError`. Warnings of a successful compile are not logged per
  occurrence: they are recorded in `FShaderCompileOutput::Diagnostics`.

## Tests and benchmarks

- `Tests/Functional/ShaderCompiler/ShaderProgramLoaderTests.cpp` covers the loader
  contract on an in-memory filesystem: name convention, explicit-file override, root
  order, cross-root includes, environment merge, duplicate/empty/missing failures,
  generic-vs-forward-pass block acceptance, forward-interface rejection (missing
  colour attribute), and cache hits shared across loads.
  `LoadDirectoryProgram` is covered on the in-memory filesystem: stage classification independent
  of file names (and ignoring non-stage files), search-root resolution, no-contract programs,
  invalid/missing/duplicate descriptions, the exactly-one-vertex-and-one-pixel rule, each inline
  block violation (name, instance, size), missing entry point and mismatched block sizes, all
  transactional (nothing registered on failure).
- `ShaderCompilerTests.cpp` also covers stage-interface/entry-point reflection,
  macro-named locations, and `ValidateForwardShaderProgram` (valid program plus one
  precise rejection per contracted property).
- `Tests/Functional/ShaderCompiler/ForwardShaderContractTests.cpp` pins the
  `Shaders` module's real `Lumen/Forward.glsl` and the `Examples` triangle
  program: virtual-include and search-root resolution, reflected offsets
  0/64/128, the double-inclusion reflection rejection, and the missing-header
  error code.
- `Tests/Functional/ShaderCompiler/ShaderCompilerTests.cpp` uses an in-memory
  filesystem (17 tests) plus 2 program-library tests (fake capturing host:
  reflected sampler creates layout+set with exact entries, sampler-less program
  exposes neither): include expansion and define prelude, cycle detection,
  std140 offsets (6×vec4 = 96 bytes), cache invalidation and hit/miss counters,
  missing/overflowing/precision-qualified binding slots, single root `#version`,
  nested includes relative to a resolved parent, same-named includes in two
  directories, repeated includes in inactive/active branches, real std140
  sizes for `mat2` and arrays, rejection of unknown types, malformed/overflowing
  arrays and partial `binding` identifier matches, plus a warning for reflected
  conditional directives.
- `Benchmarks/` targets run on `Build-Release` (`LUMEN_BENCHMARK_OPTIMIZED_BUILD`).

## Notes for agents

- `-Werror` with `-Wconversion`/`-Wsign-conversion`: explicit enum switches,
  no cross-family `static_cast`.
- Do not add a module-local hash or a hand-written C preprocessor: extend Core
  or delegate to the driver (`rules/core-first.md`). Use Core's
  `IsSpace`/`IsDecimalDigit`/`StripParam`/`ToString` and `Algo::*` instead of
  local character, formatting or iteration helpers; only GLSL-specific
  parsing stays private to the module.
- Sources are globbed at configure time: reconfigure after adding files.
- If an offline cooker or hot-reload consumer appears, extract the CPU-only
  layer into its own Core-only module; until then, keep the single-module
  boundary.
