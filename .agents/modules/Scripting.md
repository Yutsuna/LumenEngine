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
  Language backends (a later plugin per language) and the mod system build on it.

## Public surface (`Source/Scripting/Public/Scripting/`)

- `ScriptLanguage.hpp`: `IScriptLanguage` (`GetName`, `GetExtensions` with their dot, `CreateContext`) and
  `IScriptContext`, one isolated environment (`Execute` a chunk and get its values back, `HasHook`/`CallHook`
  for lifecycle functions such as `OnLoad`, `InstallApi`). `FScriptContextDesc` carries the context name,
  the directories it may load chunks from and its budgets per call (`InstructionBudget`,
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
- `ScriptLanguageRegistrar.hpp`: `FScriptLanguageRegistrar{ GetProviderScope() }.Register( Language )`, the
  one way a language plugin registers; released automatically when the module stops.

## Private surface (`Source/Scripting/Private/`)

- `ScriptingModule`: `FScriptingModule`, the provider (`LUMEN_REGISTER_ENGINE_PLUGIN`). Answers the three
  topics and registers the console commands. Config `[PluginConfigs.Scripting]`
  (`ScriptingConfig.hpp`): `bEnabled` (default true); off, nothing answers, so a language registration is
  refused.
- `ScriptLanguageCatalog`: a `TOwnedRegistry` of languages. Names and extensions are each held by one
  language (any case). The same language object registered by two modules is shared; another implementation
  under a held name is refused naming the holder module, one claiming a held extension is refused naming
  the holding language. A name must be non-empty, an extension a dot plus at least one character.
- `ScriptConsoleCommands`: `script.languages` (name and extensions of each registered language) and
  `script.api [Name]`: no argument lists the namespaces with their function count, a namespace (any case)
  lists its functions with contract and payload/reply types, a qualified function prints its schema. The
  console sees the full API; a mod sees the subset its permissions allow.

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
console stub, release of the commands).

## Known limits

- No language exists yet: `script.languages` is empty until a backend plugin registers one.
- Console variables and commands, and actor types, are not API functions of their own: they are reachable
  through the topics that already carry them (`Console.Execute`, `World.*`).
