# Module: Scripting

- **Type:** `Plugin` (static library linked whole into the games listing it in `Plugins`;
  `Source/Scripting/meson.build`). `Public/Scripting/` is the SDK of the language plugins and of the
  clients (mods, console REPL) that build on it.
- **Depends:** Core and Runtime, plus `DevConsole` while `enable_console` is true: the console commands
  of this plugin register at its start, so the console provider must have started first (the Runtime
  starts plugins in `Depends` order, then by name).
- **Status:** built. Option `enable_script_bridge` (`meson.options`, default true) adds it to
  `ModuleNames` (`Source/meson.build`) and to `LumenGameDefinition`'s `Plugins`
  (`Scripts/Meson/meson.build`): the script API is made of the bus codecs, which that option installs.
- **Role:** the scripting layer. Its core knows no VM and no script file: it defines what a language is, what a
  script can call, what it is allowed to call, and where languages register.
  It also runs the **mods**: directories of scripts, each one an engine module attached at run time.
  The Lua language lives in `Private/Lua/` and registers like any other (see "Lua backend").

## Public surface (`Source/Scripting/Public/Scripting/`)

- `ScriptLanguage.hpp`: `IScriptLanguage` (`GetName`, `GetExtensions` with their dot, `CreateContext`) and
  `IScriptContext`, one isolated environment (`Execute` a chunk and get its values back, `HasHook`/`CallHook`
  for lifecycle functions such as `OnLoad`, `InstallApi`). `FScriptContextDesc` carries the context name,
  the directories it may load chunks from (and the filesystem to read them through; null is the disk) and its budgets per call (`InstructionBudget`,
  `MemoryBudgetBytes`; zero is unlimited; an overrun is `BudgetExceeded`). A context shares the API it is
  given (`TSharedRef<const FScriptApi>`): its callbacks may outlive whoever created it.
- `ScriptApi.hpp`: `FScriptApi`, the engine as a script sees it. A **live view of the bus**, built from
  nothing: every topic with a script codec (`modules/Runtime.md`, bus scriptable) is a function
  `<Namespace>.<Member>` (namespace = up to the first dot). A `Request` returns its reply, a `Command`
  returns nothing, an `Event` is observed with `Subscribe` (calling an event, or observing a request, is
  `InvalidArguments`). A topic registered later by a module attached at run time is there at the next
  lookup; one withdrawn answers `UnknownName`. `Describe` gives the payload schema. Requests carry the
  API's caller (a mod's module name) as their `FBusRequestContext`.
- `ScriptPermissions.hpp`: `FScriptPermissions`, wildcard patterns (`MatchesWildcard`: `*`, `?`,
  case-sensitive, whole name) over qualified names, **deny by default**; `AllowEverything()` is for trusted
  contexts (the console). `FScriptApi::Find` is the single enforcement point: `Call`, `Subscribe` and
  `Describe` all go through it, `List`/`ListNamespaces` only show what is allowed, and the check precedes the
  lookup so a refusal reveals nothing about what exists. A refusal is `PermissionDenied` naming the function,
  the granted patterns and a pattern that would allow it. `FScriptApi::Grant` adds a pattern for the
  session. `FScriptApi::ReleaseRegistrations` gives back whatever the caller registered by name (console commands,
  input actions, shared worlds, guest actors): it sends every live owner-release command for that caller.
- `ScriptingService.hpp`: the topics. `Scripting.RegisterLanguage` (`FScriptLanguageRegistration`, a
  non-owning language pointer: the registering module keeps the language alive until it stops),
  `Scripting.UnregisterOwner` (`FServiceOwnerRelease`) and `Scripting.FindLanguage` (`FScriptLanguageQuery`:
  by name, else by extension, any case; `FScriptLanguageRef` is borrowed and valid until the registering
  module stops). These carry native pointers, so they have no script codec.
- `ModDescriptor.hpp`: `FModDescriptor`, the reflected schema of a mod's `mod.toml` (`Name`, `Version`,
  `Language`, `Entry`, `Dependencies`, `Capabilities`, `bHotReload`).
- `ModService.hpp`: `Scripting.ModFailed` (event, `FModFailure{ Name, Error }`: a mod that failed to load or
  broke while running), `Scripting.AttachedModChanged` (event, `Latest`, `FAttachedMod{ Name, Language }`:
  the mod the console runs scripts in, empty name = none) and `Scripting.ExecuteInMod` (request,
  `FModExecuteRequest{ Mod, Source, ChunkName }` to `FModExecuteResult`: runs a chunk in the named mod, or in
  the attached one when `Mod` is empty, **else in the console's own context**; `bAsExpression` is `Evaluate`
  instead of `Execute`; the console REPL builds on it).
- `ScriptLanguageRegistrar.hpp`: `FScriptLanguageRegistrar{ GetProviderScope() }.Register( Language )`, the
  one way a language plugin registers; released automatically when the module stops.

## Private surface (`Source/Scripting/Private/`)

- `ScriptingModule`: `FScriptingModule`, the provider (`LUMEN_REGISTER_ENGINE_PLUGIN`). Answers the three
  topics and registers the console commands. Config `[PluginConfigs.Scripting]`
  (`ScriptingConfig.hpp`): `bEnabled` (default true; off, nothing answers, so a language registration is
  refused), `bLoadMods` (default true: load the installed mods at the first frame), `ModRoots` (directories
  holding one directory per mod; empty = `<exe>/Mods`), `ModTemplateDirectory` (empty =
  `<exe>/Lumen/ModTemplate`), `StdLibraryDirectory` (empty = `<exe>/Lumen/Scripts/Std`), `ConsoleLanguage` (default
  `Lua`: the language of the console's own context), `ModInstructionBudget` and `ModMemoryBudgetBytes` (per call / per mod), `ModPollSeconds` (hot reload poll period). Hot reload
  itself follows `RuntimeConfig.bEnableHotReload`. A second constructor takes the `IFileSystem` the mods live
  on (the in-memory one in the tests).
- `ScriptContextFactory`: `FScriptContextFactory::Plan( Language, Name, SearchRoots, Api )` gives a
  `FScriptContextPlan` whose `Create` builds the context. The one place where the standard library, the filesystem and
  the budgets are added: the mods and the console go through it.
- `ScriptLanguageCatalog`: a `TOwnedRegistry` of languages. Names and extensions are each held by one
  language (any case). The same language object registered by two modules is shared; another implementation
  under a held name is refused naming the holder module, one claiming a held extension is refused naming
  the holding language. A name must be non-empty, an extension a dot plus at least one character.
- `ScriptConsoleCommands`: `script.languages` (name and extensions of each registered language) and
  `script.api [Name]`: no argument lists the namespaces with their function count, a namespace (any case)
  lists its functions with contract and payload/reply types, a qualified function prints its schema. The
  console sees the full API; a mod sees the subset its permissions allow.

## Mods (`Source/Scripting/Private/Mods/`)

A mod is a directory `<root>/<Name>/` with a `mod.toml` and an entry script (`Main` + a language
extension). The directory name must match `Name` (any case): that is what `mod.new` and the load order rely
on. `Content/Lumen/ModTemplate` is the template `mod.new` copies (`@ModName@` is replaced by the mod name).

- `ModDescriptorReader`: `ReadModDescriptor` (`Parser::FromFile`, unknown keys are errors; validates the
  name, the entry file name, the dependency names and the capabilities), `IsValidModName` (letters, digits,
  `_`, `-`), `MakeModModuleName` (`Mod.<Name>`).
- `ModDiscovery`: `DiscoverMods` over the roots, sorted by directory; the first root wins a name clash; an
  unusable directory is an issue (listed by `mod.list`), never fatal.
- `ModLoadOrder`: `OrderMods` (`Algo::TopologicalSort`): dependencies first. A missing dependency, a
  dependency cycle, and every mod depending on a refused one, are refused with a message; the others load.
- `FModScriptModule`: the `FEngineModule` named `Mod.<Name>` a loaded mod runs as. `OnStartImpl` creates the
  context, installs the API (filtered by the mod's `Capabilities` plus session grants), runs the entry script
  and the `OnLoad` hook; any failure drops the context and fails the start (the game goes on without the
  mod, nothing it registered survives). `OnStopImpl` calls `OnUnload`, gives back what the script registered by name
  (`ReleaseRegistrations`) then destroys the context. The `FModInstance` (context, plan, descriptor) is one load of one
  mod, shared with the catalog: a reload makes a new one.
- `FModManager` decides **when**; each of its parts does one thing:
  - `FModCatalog`: the known mods (`FModEntry`: descriptor, state, problem, instance, session grants), found on disk and
    by name, their load order and who depends on whom. It starts nothing.
  - `FModLoader`: turns entries into engine modules (`Engine.AttachModule` / `DetachModule`, dependents leave first) and
    keeps their state in step with the `Engine.Module*` events. A mod whose dependency fails or is unloaded fails or
    unloads with it.
  - `FModWatcher`: names the mods whose files changed (`FFileWatcher`, every `ModPollSeconds`), one quiet poll later so
    that a save in progress is not read half written. A mod that failed to load is watched too: fixing it reloads it.
  - `FModAttachment`: the mod chosen with `mod.attach`, announced on `Scripting.AttachedModChanged`.
  - `CreateModFromTemplate` (`ModTemplate`): the copy `mod.new` makes, all of it or nothing.
  The manager itself loads the installed mods at the first frame, reloads a changed mod with its dependents, and calls
  `OnUpdate( dt )` in every running mod from one `Frame.Update` subscription (bus topics hold a fixed number of
  subscribers; the number of mods is the user's). An `OnUpdate` that fails is reported once and silenced until the mod
  is reloaded. Session grants (`Grant`) are kept across reloads.
- Languages register after Scripting starts, so the **first load is at the first frame** (`Tick`), not at
  start.
- **The world of the game:** a mod reaches it by name, `Lumen.World.Find { Name = "Main" }`, when the game shares it
  (`World.Share`, `modules/Runtime.md`). It is a guest there: what it spawned leaves with it, and it cannot close it.
- `ModConsoleCommands` (dotted names like `script.api`): `mod.list` (state, problem, permissions, unusable
  directories), `mod.new <Name> [Language]`, `mod.load`, `mod.unload`, `mod.reload <Name>`, `mod.open <Name>`
  (prints the directory: no shell abstraction exists), `mod.attach <Name>` / `mod.detach` (the mod
  `Scripting.ExecuteInMod` runs in), `mod.grant <Name> <Pattern>`.

## Script from the console (`Source/Scripting/Private/Repl/`)

- `FScriptRepl`: where the text typed at the console runs. In the **attached mod** (`mod.attach`) while it runs;
  otherwise in the **console's own context**: one environment of `ConsoleLanguage`, created at the first line, named
  `Console` (the caller seen by providers), allowed to call the **whole** API (it is the developer's), built with the
  standard library as search root and the mods' budgets, and kept until the engine stops, so what a line defined is
  there for the next. `Scripting.ExecuteInMod` goes through it too (no mod named, none attached: the console's context).
  It knows no language but the one named by the config.
- `FReplConsoleCommands`:
  - `lua <text>`: a **RawLine** command (`modules/Runtime.md`): the text arrives as written, quotes and `;` included.
    It runs through `IScriptContext::Evaluate`: `1 + 2` prints `3`, a statement prints nothing (the Lua backend tries
    `return <text>` first and falls back on the statements, so a syntax error is the statements' and a call that
    fails runs once). Results print through the console's formatter: nothing for none, the value for one, an array
    for several, `<TypeName>` for an object.
  - `lua` alone enters the **input mode**: every line is script, the prompt is `lua>` (`Rainbow:lua>` once attached to
    a mod), `.exit` leaves (`modules/DevConsole.md`).
  - `run <file>`: runs a file in the same target; its extension must be one of the target's language (otherwise
    `Rejected` naming both), a missing file is `Unavailable`.
  - Tab completes `Lumen.<Namespace>.<Function>` (any case typed, the spelling of the API comes back) from the API
    the target may use: the whole one in the console, the permitted subset in a mod. Completion goes through the
    `Complete` of the command registration.

## Writing a language backend

A plugin that `Depends` on `Scripting`: implement `IScriptLanguage` and `IScriptContext`, register the
language from `OnStartImpl` with `FScriptLanguageRegistrar`, and expose `FScriptApi` however the language
likes (call `Call`/`Subscribe`/`List` lazily so a topic registered later is reachable). Convert between
`Script::FValue` and the language's values in one place; never check permissions yourself.

## Tests (`Source/Scripting/Tests/`)

Unit suites in `Functional/Scripting/`, then one whole session in `Integration/Scripting/`.

`FakeLanguage.hpp` is a language with no VM (a chunk is `<Topic> <literal>`, calling the API): it is what
proves the layer does not depend on a language. `ScriptPermissionsTests` (deny by default, wildcards,
refusal message), `ScriptLanguageCatalogTests` (lookup in any case, sharing, collisions, malformed
languages, release), `ScriptApiTests` (listing and namespaces from a live bus, a topic registered later,
request/command/event contracts, the caller seen by the provider, permissions on every way in, session
grant, withdrawn topic, a context driving the API), `ScriptingModuleTests` (registration by a plugin
module, find by name/extension, release on stop, collisions, disabled provider, console commands against a
console stub, release of the commands). The mod system: `ModDescriptorTests` (descriptor, discovery, load
order and cycles), `ModManagerTests` (a real headless `FEngineRuntime` with the fake language: load order,
failing mods and dependents, hot reload by file change, broken then fixed reload, failing `OnUpdate`,
unload cascade, `ExecuteInMod` with permissions and grants, `mod.new` from the template, manual load,
unregistered language). `ScriptReplTests` (the real Lua language behind the console stub: expressions and statements, state kept between
lines, several values, a syntax error and a failing call that runs once, the whole API from the console context with
the caller `Console`, the prompt, `run` on a file / an unknown extension / a missing file, Tab on root, namespaces
and functions); `ModManagerTests` checks `lua` follows `mod.attach` (prompt, the mod's context) and falls back on
the console's context after `mod.detach`. `FakeLanguage.hpp` also logs what its contexts did (`FFakeLog`) and
`ScriptingTestModules.hpp` holds the language host, the console stub and `FPluginScope` (the plugins a test composes,
the global registry restored after it) shared by the suites. `ModSessionTests` (integration) runs a Lua mod in a whole
headless engine with the real console, input and world: its command, its key, its actors, then unload and reload.

## Lua backend

Lua is the one script language of the engine (one language keeps the console and the mods simple), built into this
plugin rather than split into a plugin per language: the layer above stays language-agnostic, `IScriptLanguage` is
still the seam its tests drive with a fake language, but nothing else is promised.

- **External dependency:** Lua through pkg-config (`dependency(['lua5.5', 'lua5.4', 'lua'], version : '>=5.4')` in
  `Source/Scripting/meson.build`). MSYS2 ships **Lua 5.5** only (`mingw-w64-ucrt-x86_64-lua`, in
  `Scripts/Windows/LumenDeps/Private/Deps.ps1`), the Nix devshell has `lua5_5` (`Scripts/Linux/Nix/deps.nix`). The
  code builds against 5.4 too (`LUA_VERSION_NUM` guards the one signature that changed, `lua_newstate`).
- **Role:** mods written in `.lua` run on it, in the sandbox below, with the engine API as the global `Lumen`.

## What a script sees

- **Libraries:** `base`, `table`, `string`, `math`, `utf8`, `coroutine`. No `io`, `os`, `package`, `debug`,
  `dofile`, `loadfile`, `string.dump`. `load` takes text chunks only (never bytecode). `print` goes to the output of
  the language (the log by default: `[<context>] <text>`; `FLuaLanguage::SetOutputHandler` redirects it).
- **`require( name )`:** letters, digits, `_`, `-` and `.` (a directory separator), looked up as `<name>.lua` under
  each search root of the context (the mod directory, then the standard library), loaded once per state.
  Nothing outside the roots is reachable.
- **`Lumen`:** generated from `FScriptApi`, no function list in the backend, so a new engine service is there with no
  scripting code (`Source/Scripting/Private/Lua/Api/`).
  - `Lumen.<Namespace>.<Function>( payload )` calls a request (returns its reply) or a command (returns nothing);
    the payload is a table, its fields are checked and converted by the same reflection the console uses, an error
    names the field.
  - `Lumen.<Namespace>.<Event>:Subscribe( function )` observes an event and returns a subscription with
    `Unsubscribe()` and `IsActive()` (a script object like any other: `FLuaSubscription`); it ends with the context.
  - `Lumen.List( [Namespace] )` and `Lumen.Describe( "Namespace.Function" )` explore what the script may use.
  - Any other `Lumen.<Name>` is loaded as a script of the search roots: the standard library
    (`Content/Lumen/Scripts/Std`, for example `Lumen.Maths`).
  - Permissions are the ones of the mod (`Capabilities`, session grants), checked at the single point in
    `FScriptApi`. A refusal, an unknown name or a bad payload is a Lua error whose value is a table
    `{ Code = "PermissionDenied", Message = "...", [1] = code, [2] = message }` with a `__tostring`.
- **Values:** `nil`, booleans, numbers (a float holding a whole number is an integer to the engine), strings,
  tables (a sequence is an array, string keys an object, an empty table an empty object; a table mixing both or
  nested past 64 levels is refused with its path), functions (become `ICallable`), and the C++ objects the engine
  hands out (leases, actor references): userdata with the methods of their `FObjectType` (`object:Method( ... )`),
  released with the garbage collector or the context.
- **Hooks:** `OnLoad`, `OnUpdate( dt )`, `OnUnload` are the global functions the script defines (`HasHook` /
  `CallHook` read the globals raw, a metatable on `_G` is never consulted).

## Budgets

Per mod, from `FScriptContextDesc` (the Scripting config `ModInstructionBudget`, `ModMemoryBudgetBytes`):

- **Instructions** per call into the script (`Execute`, a hook, a callback): a count hook spends the budget,
  1000 instructions at a time, and raises `BudgetExceeded` when it is gone. `pcall` and `xpcall` are replaced by
  versions that **re-raise once the budget is gone**, otherwise a script could catch every error the budget
  raises and loop forever. A coroutine shares the budget of the call that resumed it.
- **Memory** per state: the allocator refuses what would pass the limit, the call fails with `BudgetExceeded`
  and what it allocated is garbage once it unwinds.

## The `longjmp` rule (read before touching the backend)

Lua raises with `longjmp`, which must never cross a C++ frame that holds an object with a destructor. The rule is
written once, in `Boundary/LuaFailure.hpp`, and each discipline has one owner:

1. **A function Lua calls does its C++ work in an inner scope that returns a value, closes (everything is
   destroyed), and only then raises or pushes.** `RunOrRaise<T>( State, Work )` is the form for a trivially
   destructible answer (a member kind, a boolean, a status); `ValueFunction<Body>` (`Marshal/`) is the form for a
   script value, which is pushed under pcall. The error to raise is a trivially destructible `FLuaFailure`.
2. **Whatever can raise from C++ runs as a C function under `lua_pcall`**: pushing a value or a userdata
   (`PushProtected`), taking a registry reference (`FLuaFunction::Capture`), every call from C++ into the state
   (`FLuaState::RunProtected`: hooks, callbacks, the install of the API). A failure comes back as a status.
3. **Reading the stack never raises** (`ReadValue`, `ReadArguments` use raw accessors only), so it can run under
   live C++ objects.

The userdata of the backend is one type, `FOpaqueBox` (a shared engine object or callable), with a tag in its first
member; scripts cannot forge a userdata, and the backend opens no library that makes one.

## Source layout (`Source/Scripting/Private/Lua/`)

The Lua language is private to the plugin: `FScriptingModule` owns an `FLuaLanguage` and registers it in the
catalog at `OnStartImpl` under its own name, like any other language; nothing outside `Lua/` includes these headers.

The code is **layered**, one folder per layer, and a layer includes only the layers above it in this list (a lower
folder never includes a higher one). One file holds one responsibility; none exceeds what fits on a screen or two.

| Layer | Holds | Knows |
| --- | --- | --- |
| `Boundary/` | `FLuaFailure` + `Raise` + `RunOrRaise` (the longjmp rule); the error object scripts catch (`LuaErrorObject`: push, read, traceback handler) | the C API only |
| `State/` | `FLuaState` (owns the `lua_State`, enters it with `RunProtected`, `FCallScope`), `FLuaMemoryBudget` (the allocator), `FLuaInstructionBudget` (the count hook), `ILuaHost` (the narrow seam to whoever owns the state) | Boundary |
| `Marshal/` | the conversion `FValue` <-> stack (`LuaValueReader`, `LuaValueWriter`, `ValueFunction`), `FOpaqueBox` + the metatables of engine objects and callables (`LuaBox`, `LuaOpaqueBinding`), `FLuaFunction` (a Lua function as an `ICallable`), `Invoke` (calling a Lua function from C++) | Boundary, State |
| `Sandbox/` | `OpenSandbox` (the library whitelist), `LuaBaseOverrides` (`print`, `load`, budget-aware `pcall`/`xpcall`), `LuaModules` (`require`) | Boundary, State, Marshal |
| `Api/` | the global `Lumen`: `LuaApi` (root), `LuaApiNamespace`, `LuaApiFunction`, `LuaApiEvent`, `FLuaSubscription`, `LuaApiAccess` | Boundary, State, Marshal, Sandbox (`require`) |
| `Context/` | `FLuaContext`: `IScriptContext` + `ILuaHost`, nothing else | everything below |
| (root) | `FLuaLanguage` | Context |

- **The host seam.** The libraries and the `Lumen` binding never include the context: they ask `ILuaHost` (the
  descriptor, the file system `require` reads from, the installed API, the output of `print`). A state is found from
  a `lua_State` (a coroutine too) through `FLuaState::Of`, which reads the main state's extra space.
- **A function the engine holds** (`FLuaFunction`) reaches its state through an `FLuaStateLink` that the state clears
  before closing, so a callback that outlives its mod (an engine subscription) answers `Unavailable`. A function
  that fails is disabled until its mod is reloaded: a broken per-frame callback does not fail and log every frame.
- **Each unit owns the registry state it needs** (the error metatable, the callable metatable and the object type
  cache, the loaded modules): `OpenSandbox` calls their `Create...`/`Install...` once per state.
- **Adding something to a script** is adding one file in the layer it belongs to: a new library goes in `Sandbox/`, a
  new kind of member of the `Lumen` table in `Api/`; neither touches the context.

## Lua tests (`Source/Scripting/Tests/Functional/Scripting/Lua/`)

`LuaContextTests` (values, `Evaluate` (expression first, statements otherwise, a call that fails runs once), errors with traceback, `print`, hooks, instruction and memory budgets including the
`pcall`/coroutine escapes, sandbox, `load`, `require`), `LuaApiTests` (request, command, event, `Unsubscribe`,
release with the context, a failing callback, payload errors with their path, permissions and the error object a
script catches, grants, `List`/`Describe`, the standard library, objects and their release, **10 000 errors raised
from thunks**), `LuaStdTests` (the matrices of `Lumen.Maths` are those of the engine). `ScriptingModuleTests` checks that
the provider registers Lua and that its contexts run. `LuaTestSupport.hpp` is the engine side (one topic per contract, a
lease object) and the fixture.

## Lua known limits

- A Lua function passed to the engine is held by a registry reference; a script that keeps thousands of
  subscriptions pays for them in its memory budget.
- `load` with a function chunk (a reader) is not supported.
- An empty table is an empty **object**: a field that wants an empty array receives an error that names it.
- A chunk typed at the console runs with the budgets of a mod: an endless `while true do end` ends in
  `BudgetExceeded`, and the console's context goes on.
- A script registers console **commands** (`Lumen.Console.RegisterScriptCommand`), not console variables: those bind
  native accessors. A command with an optional argument reads and writes a value of the script just as well.
- The Std library has `Maths` only.

## Known limits

- A mod runs on a registered language: `script.languages` lists them (`Lua` is always there).
- A mod keeps no state across a reload: `OnLoad` starts from scratch. `Dependencies` are names, without versions.
- The in-memory filesystem cannot create files through a handle: the `mod.new` test runs on the real disk
  beside the test binary.
- Actors of a C++ type can be spawned from a script; an actor whose behaviour is written in a script cannot, since
  actors run on the world's workers and a mod's state belongs to the game thread.
