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
- **Role:** the language-agnostic layer of scripting. It knows no VM and no script file: it defines what a
  language is, what a script can call, what it is allowed to call, and where languages register.
  It also runs the **mods**: directories of scripts, each one an engine module attached at run time.
  Language backends (one plugin per language: `ScriptingLua`, `modules/ScriptingLua.md`) plug into it.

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
  session.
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
  the attached one when `Mod` is empty; the console REPL builds on it).
- `ScriptLanguageRegistrar.hpp`: `FScriptLanguageRegistrar{ GetProviderScope() }.Register( Language )`, the
  one way a language plugin registers; released automatically when the module stops.

## Private surface (`Source/Scripting/Private/`)

- `ScriptingModule`: `FScriptingModule`, the provider (`LUMEN_REGISTER_ENGINE_PLUGIN`). Answers the three
  topics and registers the console commands. Config `[PluginConfigs.Scripting]`
  (`ScriptingConfig.hpp`): `bEnabled` (default true; off, nothing answers, so a language registration is
  refused), `bLoadMods` (default true: load the installed mods at the first frame), `ModRoots` (directories
  holding one directory per mod; empty = `<exe>/Mods`), `ModTemplateDirectory` (empty =
  `<exe>/Lumen/ModTemplate`), `StdLibraryDirectory` (empty = `<exe>/Lumen/Scripts/Std`), `ModInstructionBudget`
  and `ModMemoryBudgetBytes` (per call / per mod), `ModPollSeconds` (hot reload poll period). Hot reload
  itself follows `RuntimeConfig.bEnableHotReload`. A second constructor takes the `IFileSystem` the mods live
  on (the in-memory one in the tests).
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
  mod, nothing it registered survives). `OnStopImpl` calls `OnUnload` then destroys the context. The
  `FModInstance` (context, API, descriptor) is shared with the manager.
- `FModManager`: discovers, orders, loads (`Engine.AttachModule`, a factory building the module), unloads
  (`Engine.DetachModule`, dependents first), reloads (a mod and its dependents: all detached, then attached
  again in load order), polls the mod directories (`FFileWatcher`, every `ModPollSeconds`, one quiet poll of
  debounce so a save in progress is not read half written) and calls `OnUpdate( dt )` in every running mod
  from one `Frame.Update` subscription (bus topics hold a fixed number of subscribers; the number of mods is
  the user's). An `OnUpdate` that fails is reported once and silenced until the mod is reloaded. A mod
  whose dependency fails or is unloaded fails or unloads with it. Session grants (`Grant`) are kept across
  reloads.
- Languages register after Scripting starts, so the **first load is at the first frame** (`Tick`), not at
  start.
- `ModConsoleCommands` (dotted names like `script.api`): `mod.list` (state, problem, permissions, unusable
  directories), `mod.new <Name> [Language]`, `mod.load`, `mod.unload`, `mod.reload <Name>`, `mod.open <Name>`
  (prints the directory: no shell abstraction exists), `mod.attach <Name>` / `mod.detach` (the mod
  `Scripting.ExecuteInMod` runs in), `mod.grant <Name> <Pattern>`.

## Writing a language backend

A plugin that `Depends` on `Scripting`: implement `IScriptLanguage` and `IScriptContext`, register the
language from `OnStartImpl` with `FScriptLanguageRegistrar`, and expose `FScriptApi` however the language
likes (call `Call`/`Subscribe`/`List` lazily so a topic registered later is reachable). Convert between
`Script::FValue` and the language's values in one place; never check permissions yourself.

## Tests (`Source/Scripting/Tests/Functional/Scripting/`)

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
unregistered language). `FakeLanguage.hpp` also logs what its contexts did (`FFakeLog`) and
`ScriptingTestModules.hpp` holds the language host and the console stub shared by the suites.

## Known limits

- A mod runs only when a language backend is linked: `script.languages` lists them (`Lua` with `ScriptingLua`).
- What a script registers **by name** with a provider on the mod's behalf (a console command through
  `Console.RegisterCommand`, for example) is attributed to the caller module `Mod.<Name>` and released with
  it; the Lua backend does not wrap console registration yet (`modules/ScriptingLua.md`).
- The in-memory filesystem cannot create files through a handle: the `mod.new` test runs on the real disk
  beside the test binary.
- Console variables and commands, and actor types, are not API functions of their own: they are reachable
  through the topics that already carry them (`Console.Execute`, `World.*`).
