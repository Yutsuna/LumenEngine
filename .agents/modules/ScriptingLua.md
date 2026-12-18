# Module: ScriptingLua

- **Type:** `Plugin` (static library linked whole into the games listing it in `Plugins`;
  `Source/ScriptingLua/meson.build`). No public headers: a game uses the language through the Scripting layer.
- **Depends:** Core, Runtime and Scripting (the Runtime starts plugins in `Depends` order, so Scripting answers
  `Scripting.RegisterLanguage` before this plugin registers).
- **External dependency:** Lua through pkg-config (`dependency(['lua5.5', 'lua5.4', 'lua'], version : '>=5.4')`).
  MSYS2 ships **Lua 5.5** only (`mingw-w64-ucrt-x86_64-lua`, in `Scripts/Windows/LumenDeps/Private/Deps.ps1`), the Nix
  devshell has `lua5_5` (`Scripts/Linux/Nix/deps.nix`). The code builds against 5.4 too (`LUA_VERSION_NUM`
  guards the one signature that changed, `lua_newstate`); the engine targets whatever the toolchain provides.
- **Status:** built. Part of the same option as Scripting: `enable_script_bridge` (default true) adds it to
  `ModuleNames` (`Source/meson.build`) and to `LumenGameDefinition`'s `Plugins` (`Scripts/Meson/meson.build`).
- **Role:** the `Lua` language of the scripting layer (`IScriptLanguage` / `IScriptContext`): mods written in `.lua`
  run on it, in the sandbox below, with the engine API as the global `lumen`.

## What a script sees

- **Libraries:** `base`, `table`, `string`, `math`, `utf8`, `coroutine`. No `io`, `os`, `package`, `debug`,
  `dofile`, `loadfile`, `string.dump`. `load` takes text chunks only (never bytecode). `print` goes to the output of
  the language (the log by default: `[<context>] <text>`; `FLuaLanguage::SetOutputHandler` redirects it).
- **`require( name )`:** letters, digits, `_`, `-` and `.` (a directory separator), looked up as `<name>.lua` under
  each search root of the context (the mod directory, then the standard library), loaded once per state.
  Nothing outside the roots is reachable.
- **`lumen`:** generated from `FScriptApi`, no function list in the backend, so a new engine service is there with no
  scripting code (`Source/ScriptingLua/Private/Lua/LuaApiBinding.cpp`).
  - `lumen.<Namespace>.<Function>( payload )` calls a request (returns its reply) or a command (returns nothing);
    the payload is a table, its fields are checked and converted by the same reflection the console uses, an error
    names the field.
  - `lumen.<Namespace>.<Event>:Subscribe( function )` observes an event and returns a subscription with
    `Unsubscribe()` and `IsActive()`; it ends with the context.
  - `lumen.List( [Namespace] )` and `lumen.Describe( "Namespace.Function" )` explore what the script may use.
  - Any other `lumen.<Name>` is loaded as a script of the search roots: the standard library
    (`Content/Lumen/Scripts/Std`, for example `lumen.Maths`).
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

Lua raises with `longjmp`, which must never cross a C++ frame that holds an object with a destructor. The backend
keeps that true by construction (`LuaCommon.hpp` explains it, `LuaThunk.hpp` implements it):

1. **A function Lua calls is a thunk**: `ValueThunk<Body>` runs the C++ body in an inner scope that returns a
   value, closes (everything is destroyed), and only then pushes the reply or raises. The error to raise is a
   trivially destructible `FRaise`.
2. **Whatever can raise from C++ runs as a C function under `lua_pcall`**: pushing a value or a userdata
   (`PushProtected`), taking a registry reference (`ReferenceFunction`), every call from C++ into the state
   (`FLuaContext::RunProtected`: hooks, callbacks, the install of the API). A failure comes back as a status.
3. **Reading the stack never raises** (`ReadValue`, `ReadArguments` use raw accessors only), so it can run under
   live C++ objects.

The userdata of the backend (`FObjectBox`, `FCallableBox`, `FSubscriptionBox`) carry a tag in their first member;
scripts cannot forge a userdata, and the backend opens no library that makes one.

## Source layout (`Source/ScriptingLua/Private/`)

- `ScriptingLuaModule`: `FScriptingLuaModule`, the plugin: owns the language and registers it with
  `FScriptLanguageRegistrar` from `OnStartImpl`. A refusal (Scripting disabled) is logged, not an error.
- `Lua/LuaLanguage`: `FLuaLanguage` (`Lua`, `.lua`, output handler).
- `Lua/LuaContext`: `FLuaContext`, one `lua_State` per context, its allocator and budgets, `RunProtected`.
- `Lua/LuaCommon`: the error object, the context lookup (the main state's extra space, inherited by coroutines),
  the message handler that adds the traceback.
- `Lua/LuaValue`, `Lua/LuaThunk`: the one conversion `FValue` <-> Lua and the thunk shape.
- `Lua/LuaCallable`: `FLuaCallable`, a Lua function as an `ICallable`. It reaches its context through a link the
  context clears before closing, so a callable that outlives it (an engine subscription) answers `Unavailable`.
  A callable that fails is disabled until its mod is reloaded: a broken per-frame callback does not fail and
  log every frame.
- `Lua/LuaSandbox`, `Lua/LuaApiBinding`: the environment and the `lumen` table.

## Tests (`Source/ScriptingLua/Tests/Functional/ScriptingLua/`)

`LuaContextTests` (values, errors with traceback, `print`, hooks, instruction and memory budgets including the
`pcall`/coroutine escapes, sandbox, `load`, `require`), `LuaApiTests` (request, command, event, `Unsubscribe`,
release with the context, a failing callback, payload errors with their path, permissions and the error object a
script catches, grants, `List`/`Describe`, the standard library, objects and their release, **10 000 errors raised
from thunks**), `LuaModuleTests` (registration with the scripting layer, release on stop, start without a
scripting provider). `LuaTestSupport.hpp` is the engine side (one topic per contract, a lease object) and the
fixture. The mod system end to end runs in the game: see the launch proof in the story.

## Known limits

- A Lua function passed to the engine is held by a registry reference; a script that keeps thousands of
  subscriptions pays for them in its memory budget.
- `load` with a function chunk (a reader) is not supported.
- An empty table is an empty **object**: a field that wants an empty array receives an error that names it.
- Console commands and variables a script wants to register are not wrapped yet (`Console.RegisterCommand` takes
  native pointers); the `Console.*` topics that carry a payload are reachable.
- The Std library has `Maths` only.
