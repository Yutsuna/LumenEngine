---
name: Lua Modding
description: Learn to write Lua mods for Lumen games (mod.toml, capabilities, hooks, hot reload, require, sandbox/budgets), use the Std API namespaces, and fiddle live in the Lua dev console with a ready-to-run playground script
---

# Lua modding and the dev console

This is the mod-author guide. The engine-side guide (exposing a service, an
object type, an actor type to Lua) is `skills/scripting-and-console.md`; the
contracts are owned by `modules/Scripting.md` (Lua backend, permissions, mods,
budgets), `modules/DevConsole.md` (console provider, view, config) and
`modules/Content.md` (packaging of `Lumen/Scripts/Std` and `Lumen/ModTemplate`).

**Path convention.** Agent-doc paths under `rules/`, `commands/`, `skills/`,
`modules/`, `agents/` and `workflows/` are relative to `.agents/`
(`AGENTS.md:12-13`); repository paths under `Source/`, `Examples/` and `Scripts/`
are relative to the repository root.

---

## 1. The mod model in one minute

- A mod is a directory `<root>/<Name>/` containing `mod.toml` and an entry
  script (`Entry` + the language extension, so `Entry = "Main"` → `Main.lua`).
  The default root is `<Game>.resources/Mods/`, beside the executable and read by
  this game alone; a game can ship mods from its
  `Private/Mods/` (packaged beside the executable, reconfigure the build after
  adding files).
- The directory name must match `Name` (any case); valid names use letters,
  digits, `_` and `-`. `Mod.New` and the load order rely on it.
- A loaded mod runs as an engine module named `Mod.<Name>`: deleting/stopping
  it gives back everything it registered by name (input bindings, shared
  worlds, guest actors, subscriptions, leases).
- A mod cannot add actor behaviour in Lua: it spawns C++ actor types that the
  game/engine registered (for example `"StaticActor"`), then drives them with
  its hooks and event subscriptions on the game thread.
- A mod exposes behaviour as ordinary global Lua functions, not console
  commands. The console attaches to a mod or targets it explicitly (section 4).

## 2. Create and configure a mod

From the game console (no mod attached, or any context):

```lua
Lumen.Mod.New { Name = "Rainbow" }
```

That copies `Lumen/ModTemplate` (`Source/Content/Public/Lumen/ModTemplate/`,
`@ModName@` replaced) to `<ModRoots>/Rainbow/` and loads it. The template is:

```toml
Name = "@ModName@"
Version = "0.1.0"
Language = "Lua"
Entry = "Main"
Dependencies = []
Capabilities = []
bHotReload = true
```

| Field | Meaning |
| --- | --- |
| `Name` | Mod name; must match the directory name (case-insensitive match) |
| `Version` | Free-form version string |
| `Language` | Script language name; `Lua` is the engine language |
| `Entry` | Entry chunk name without extension (`Main` → `Main.lua`) |
| `Dependencies` | Names of mods that must load first (topological order; missing dependency/cycle refuses the mod) |
| `Capabilities` | Wildcard patterns over API names (qualified names such as `World.Find`), **deny by default** |
| `bHotReload` | Per-mod hot-reload flag (final enablement also follows `RuntimeConfig.bEnableHotReload`) |

Unknown keys in `mod.toml` are errors. `Mod.List {}` shows each mod's state
(`Unloaded`/`Loading`/`Loaded`/`Failed`), problem and effective permissions,
plus discovery issues (`LumenModInfo`, `LumenModIssue` in `Std/Mod.lua`).

Plugin configuration that moves mod content around lives in
`[PluginConfigs.Scripting]` (`modules/Scripting.md`): `bLoadMods` (default true,
loads installed mods at the first frame), `ModRoots`, `ModTemplateDirectory`,
`StdLibraryDirectory`, `ConsoleLanguage`, `ModInstructionBudget`,
`ModMemoryBudgetBytes`, `ModPollSeconds`.

### Lifecycle hooks and hot reload

`Main.lua` defines global functions; the engine reads them raw (a metatable on
`_G` is never consulted):

```lua
function OnLoad ()
end

function OnUpdate (DeltaTime)
end

function OnUnload ()
end
```

- `OnLoad` runs after the entry chunk; a failure fails the start and nothing
  the mod registered survives.
- `OnUpdate(DeltaTime)` runs once per frame for every running mod. A failing
  `OnUpdate` is reported once and then silenced until the mod is reloaded.
- `OnUnload` runs when the mod stops. There is nothing to undo manually: keys,
  subscriptions, actors and leases are given back by the engine.
- Saving a file in a running mod triggers hot reload (after one quiet poll);
  a mod that failed to load is watched too, so fixing it reloads it. State is
  **not** kept across a reload: `OnLoad` starts from scratch.
- Manual control: `Lumen.Mod.Load`, `Unload`, `Reload`, `Attach`, `Detach`,
  `GetDirectory`, `Grant` — all take a name where relevant and return
  structured results naming affected mods (including dependents), never
  preformatted console sentences.

## 3. Capabilities, sandbox and budgets

- **Permissions are deny by default** and checked at one point (`FScriptApi`)
  for `Call`, `Subscribe` and `Describe`. `List`/`ListNamespaces` only show
  what is allowed, and the refusal happens before lookup. Patterns support
  `*`, `?`, are case-sensitive and match the whole qualified name.
  `Renderer.Create*` allows `Renderer.CreatePrimitive`, `CreateGeometry` and
  `CreateMaterial`. Events need permission too (`Frame.Update`, etc.).
- A refusal is `PermissionDenied` and names the missing pattern. `Mod.Detach`
  needs no capability: the console can always leave an attached mod. For a live
  session, grant without editing files, from the console's own context (`Mod.Grant`
  needs a capability in an attached mod):
  `Lumen.Mod.Grant { Name = "Rainbow", Pattern = "World.*" }`. Grants survive
  reloads.
- **Lua environment:** `base`, `table`, `string`, `math`, `utf8`, `coroutine`.
  No `io`, `os`, `package`, `debug`, `dofile`, `loadfile`, `string.dump`.
  `load` accepts text chunks only. `require( name )` allows letters, digits,
  `_`, `-`, `.` (`.` is a directory separator), looks for `<name>.lua` first
  under the mod directory, then the standard library, and loads each module
  once per state. Nothing outside the search roots is reachable.
- **Values:** `nil`, booleans, numbers (a whole-valued float becomes an
  integer), strings, tables, functions, and engine objects as userdata.
  A sequence becomes an array, string keys an object, and an **empty table is
  an empty object** — to pass an empty array field, the schema must accept it;
  a mixed table or nesting past 64 levels is refused with its path.
- **Budgets:** instructions per call into the script and memory per mod state
  (`ModInstructionBudget`, `ModMemoryBudgetBytes`). `pcall`/`xpcall` re-raise
  `BudgetExceeded` once the budget is gone, and a coroutine shares the budget
  of the call that resumed it. Keep long work out of a single call; split it
  across `OnUpdate` ticks or events.
- **Errors** are Lua error tables `{ Code = "PermissionDenied", Message = "...",
  [1] = code, [2] = message }` with `__tostring`; `pcall` can inspect them.
- `print` in a mod writes to the engine log as `[<context>] <text>`; in the
  console stream it publishes a `Result` line immediately.

## 4. The Std API (`Source/Content/Public/Lumen/Scripts/Std/`)

The `Std/*.lua` files are hand-written LuaLS `---@meta` declarations for
editor/LSP only — they are **never executed by the VM**. The live source of
truth is the bus: `Lumen.<Namespace>.<Function>( payload )` exists
automatically for every scriptable topic, and the `Std/*.lua` files
are CI-checked against the live topics and reflected fields
(`Source/Scripting/Tests/Integration/Scripting/LuaStdApiTests.cpp`). Do not copy them into a mod or
`require` them.

Call convention:

- Request → returns its reply table; Command → returns nothing; Event →
  `Lumen.Namespace.Event:Subscribe( function ( Payload ) ... end )` returns a
  subscription object with `Unsubscribe()` and `IsActive()`. **Keep it in a
  variable**: the subscription ends when Lua collects the object.
- `Lumen.List( [Namespace] )` lists namespaces or allowed functions;
  `Lumen.Describe( "Namespace.Function" )` returns the payload schema.
- Fields of a request table are checked by reflection; an error names the
  offending field.
- Optional-plugin namespaces (`Overlay`, `Console`) are still reachable on the
  bus at runtime but have **no Std file yet** (`modules/Scripting.md`). The
  `Console` payloads live in `Source/Runtime/Public/Services/ConsoleService.hpp`.

| Std file | Namespace / root | Surface |
| --- | --- | --- |
| `_Lumen.lua` | `Lumen` root | `Lumen.List`, `Lumen.Describe`; aliases `LumenVec3` (`{X,Y,Z}`), `LumenMat4` (4 columns of 4 numbers), `LumenKey`; `LumenSubscription:Unsubscribe()/IsActive()` |
| `Maths.lua` | `Lumen.Maths` (native C++ table, not a Lua file at runtime) | Vectors/matrices (`Vec2/3/4`, `Add`, `Sub`, `ScaleVector`, `Length`, `Normalize`, `Identity`, `Translate`, `Scale`, `Multiply`, `RotateX/Y/Z`, `Perspective`, `Orthographic`, `LookAt`, `TransformPoint/Direction/Normal`, `Determinant3`, `Dot`, `Cross`, `NormalizeOr`, `IsEqual`, scalars, constants `Pi/TwoPi/HalfPi/DegToRad/RadToDeg`) |
| `World.lua` | `Lumen.World` + `LumenWorld`, `LumenActor` | `Create`, `Share`, `Find`, `GetStatistics`, `UnregisterOwner`, `TickFailed` event; world `Spawn(Type, Options)`, `DestroyActor`, `AttachMesh`, `DetachMesh`, `IsValid`, `GetWorldId`, `Close`; actor `Post(Message, Payload)`, `IsValid`, `GetId`, `GetWorldId` |
| `Renderer.lua` | `Lumen.Renderer` | `OpenSession`, `CreateGeometry`, `CreatePrimitive`, `CreateMaterial`, `Resize`, `GetTechnique`, `SetTechnique`, `GetSettings`, `SetSettings` (names only what changes; meaning, range and default of each setting in the Std file); events `FrameCompleted`, `AssetFailed`, `TechniqueChanged`, `SettingsChanged`; session/geometry/material objects (`IsActive`, `IsValid`, `GetId`, `Reset`) |
| `Environment.lua` | `Lumen.Environment` | `Create`, `Drive`, `Reset`, event `RenderStateChanged`; environment object `IsValid`, `GetId`, `Reset` |
| `Orbit.lua` | `Lumen.Orbit` | `Create`, `Reset`; orbit object `IsValid`, `GetId`, `Reset` |
| `Input.lua` | `Lumen.Input` | `Capture`, `RegisterAxis`, `RegisterButton`, `UnregisterOwner`, `ReleaseCapture`; events `KeyDown`, `KeyUp`, `Text`, `MouseDown`, `MouseUp`, `MouseDoubleClick`, `MouseMove`, `MouseWheel`, `FocusChanged`, `CaptureChanged` |
| `Frame.lua` | `Lumen.Frame` | events `Input`, `Update`, `PreRender` (payload `DeltaSeconds`, `Alpha`) |
| `Runtime.lua` | `Lumen.Runtime` | `GetLoopSettings`, `SetLoopSettings` |
| `Debug.lua` | `Lumen.Debug` | `GetStats`, `GetStat( "Frame.FrameRate" )`, `FindStats { Names = { "Memory.*" } }`, `DisplayInfo { Level = 0..4, Names = { "Load.*" } }` (on screen: `modules/DevConsole.md`), `SetStat`, `StartCapture`, `StopCapture` (see "Measure a mod" below), `UnregisterOwner`; events `Sampled` (every 0.25 s), `DisplayChanged`, `CaptureFinished`. A value with no source is `nil`, never 0 |
| `Scripting.lua` | `Lumen.Scripting` | `Execute`, `RunFile`, `Complete`, `GetPrompt`, `ListLanguages`, `UnregisterOwner`; events `ModFailed`, `AttachedModChanged` |
| `Mod.lua` | `Lumen.Mod` | `List`, `New`, `Load`, `Unload`, `Reload`, `GetDirectory`, `Attach`, `Detach`, `Grant` |

Minimal verified mod pattern (same shapes as
`Examples/PathTracingGame/Private/Mods/PathTracingProps/`):

```lua
-- mod.toml
-- Name = "Rainbow"
-- Capabilities = ["World.Find", "Renderer.Create*"]

local World
local Ball

function OnLoad ()
    World = Lumen.World.Find { Name = "Main" }
    local Mesh = {
        Geometry = Lumen.Renderer.CreatePrimitive { Shape = "Sphere", Size = { 1, 1, 1 } },
        Material = Lumen.Renderer.CreateMaterial { Surface = { BaseColor = { 1, 0.2, 0.2 } } },
    }
    Ball = World:Spawn("StaticActor", {
        Transform = Lumen.Maths.Translate { 0, 1, 0 },
        Mesh = Mesh,
    })
end

function Pop ()
    World:DestroyActor( Ball )
end
```

`World` comes from `World.Find { Name = "Main" }` only when the game shares its
world under that name (`World.Share`, as `PathTracingGame` does). A mod is a
guest: what it spawns leaves with it, and it cannot close the world.

Larger mods split code across files in the mod directory and `require` them
(`Examples/PathTracingGame/Private/Mods/PathTracingProps/` has `Main.lua`,
`Scene.lua`, `Props.lua`, `Console.lua`). `PathTracingProps/Console.lua` is a
plain Lua module exposing scene functions; it is not a console command registry.

### Measure a mod

A mod publishes its own numbers with `Debug.SetStat`, and records them with those of the engine:

```lua
-- mod.toml
-- Name = "Boss"
-- Capabilities = ["Debug.SetStat", "Debug.StartCapture", "Debug.CaptureFinished"]

local Enemies = 12

local function ShowEnemies ()
    Lumen.Debug.SetStat { Name = "Enemies", Value = Enemies }
end

function OnLoad ()
    ShowEnemies()
    Lumen.Debug.CaptureFinished:Subscribe( function( Result )
        local FrameRate = Result.Summary["Frame.FrameRate"]
        if FrameRate then
            print( string.format( "%.0f images/s on average, %.0f at worst", FrameRate.Mean, FrameRate.Min ) )
        end
        print( Result.File or "The capture was not written" )
    end )
    Lumen.Debug.StartCapture { Name = "Boss", Seconds = 30, Names = { "Frame.*", "Load.*", "Custom.*" } }
end

-- Call it when the number changes, not at every frame.
function OnEnemyKilled ()
    Enemies = Enemies - 1
    ShowEnemies()
end
```

From the console, the number is a statistic like any other:

```lua
Lumen.Debug.GetStat( "Custom.Mod.Boss.Enemies" )               -- 12
Lumen.Debug.DisplayInfo { Level = 1, Names = { "Custom.*" } }  -- on screen, under the frame rate
Lumen.Debug.StopCapture {}                                     -- before the 30 seconds are over
```

- A name is one word: letters, digits, `_`, `-`. Ending with `Milliseconds`, `Percent` or `Bytes`, it is displayed with that
  unit. `Value = nil` keeps the name without a value. The numbers of a mod go away when it is unloaded.
- The capture is `Captures/Boss.json`, next to the executable. A capture replaces the file of the same name, and only one
  runs at a time. It holds one value per sample in `Series`, `null` where there was none:

```json
{
  "Name": "Boss",
  "Period": 0.25,
  "Seconds": [ 0.25, 0.5 ],
  "Series": { "Frame.FrameRate": [ 143.8, 141.2 ], "Load.Bottleneck": [ "Gpu", "Gpu" ], "Custom.Mod.Boss.Enemies": [ 12, 11 ] },
  "Summary": { "Frame.FrameRate": { "Min": 141.2, "Max": 143.8, "Mean": 142.5, "Median": 142.5, "P95": 143.8 } }
}
```

  `Summary` also has `P99`, `StdDev` and `CoefficientOfVariation`. It covers numbers only, and ignores the gaps.

## 5. Using the in-game developer console (`Source/DevConsole/`)

The console is a Lua-only REPL over `Scripting` (`modules/DevConsole.md`,
`modules/Scripting.md`). Every non-blank line is evaluated directly by
`Scripting.Execute` with `bAsExpression = true`; there is no `lua` prefix and
no builtins such as `echo`, `help`, `get`, `call`, `quit` or `mod.*`.

- **Toggle:** `GraveAccent` by default, matched by **physical** key position
  (the key above Tab: `²` on AZERTY, `` ` `` on QWERTY); `ToggleKeys` is
  configurable in `[PluginConfigs.DevConsole]`. `Lumen.Console.Toggle {}` does
  the same.
- **Prompt:** `lua>` in the console's own context, `<Mod>:lua>` while a mod is
  attached.
- **Persistence:** the console context keeps globals and definitions between
  lines; an expression's value prints, a statement prints nothing, several
  returned values print as an array, strings raw, containers as indented JSON.
  `print(...)` writes a `Result` line immediately. Errors become an `Error`
  line and the `FScriptError` result.
- **Editor keys:** Enter runs, Shift+Enter starts a new line (a multi-line
  submission is one Lua chunk); Tab/Shift+Tab completes/cycles the `Lumen`
  root, namespaces and functions; Up/Down walks the history; Escape closes.
  Ctrl+L clears the output, Ctrl+C clears the typed line.
- **Useful console calls:**

```lua
Lumen.List("Renderer")
Lumen.Describe("Renderer.CreatePrimitive")
Lumen.Mod.List {}
Lumen.Mod.Attach { Name = "Rainbow" }
Pop()                                -- now runs inside Rainbow's context
Lumen.Mod.Detach {}
Lumen.Scripting.RunFile { File = "path/to/script.lua" }
Lumen.Console.Clear {}
Lumen.Console.SetTheme { Theme = "Latte" }   -- Latte|Frappe|Macchiato|Mocha, case-insensitive
Lumen.Runtime.SetLoopSettings { MaxFrameRate = 60, MaxFrameTime = 0.1 }
```

Attaching matters for permissions and globals: while a mod is attached, lines
run in that mod's context with its `Capabilities` and its globals; otherwise
they run in the console's own context, which may call the whole API. A mod
cannot inject globals into the console context — attach it or target it
explicitly with `Lumen.Scripting.Execute { Mod = "Rainbow", Source = "...",
bAsExpression = true }`. Console chunks still run under the mod budgets, so an
endless loop ends in `BudgetExceeded` without killing the console context.

## 6. Dev-console playground script

This script installs a `Play` helper table in the **console context** (keep no
mod attached, or run `Lumen.Mod.Detach {}` first, so it is not executed with a
mod's restricted capabilities). Run it either by saving it as
`playground.lua` and typing `Lumen.Scripting.RunFile { File = "playground.lua" }`
or by submitting the whole block in the console (Shift+Enter for new lines).

```lua
-- Dev-console playground for games sharing a world named "Main"
-- (e.g. the PathTracingGame example).
Play = Play or {}
Play.Actors = Play.Actors or {}

local function MainWorld ()
    local World = Lumen.World.Find { Name = "Main" }
    if not World or not World:IsValid() then
        error("World 'Main' is not shared with scripts")
    end
    return World
end

function Play.Api ( Namespace )
    local Names = Lumen.List( Namespace )
    table.sort( Names )
    for _, Name in ipairs( Names ) do
        print( Name )
    end
    return #Names
end

function Play.Schema ( Name )
    return Lumen.Describe( Name )
end

function Play.Spawn ( Shape, Size, Color, Position )
    local Geometry = Lumen.Renderer.CreatePrimitive {
        Shape = Shape or "Sphere",
        Size = Size or { 1, 1, 1 },
    }
    local Material = Lumen.Renderer.CreateMaterial {
        Surface = { BaseColor = Color or { 0.8, 0.8, 0.8 }, Roughness = 0.4 },
    }
    local Actor = MainWorld():Spawn("StaticActor", {
        Transform = Lumen.Maths.Translate( Position or { 0, 1, 0 } ),
        Mesh = { Geometry = Geometry, Material = Material },
    })
    table.insert( Play.Actors, Actor )
    return Actor
end

function Play.Clear ()
    local World = MainWorld()
    for _, Actor in ipairs( Play.Actors ) do
        if Actor:IsValid() then
            World:DestroyActor( Actor )
        end
    end
    Play.Actors = {}
end

function Play.Fps ( MaxFrameRate )
    return Lumen.Runtime.SetLoopSettings { MaxFrameRate = MaxFrameRate }
end

function Play.Stats ()
    return Lumen.Debug.GetStats {}
end

function Play.Theme ( Name )
    return Lumen.Console.SetTheme { Theme = Name }
end

print("Play ready: Play.Api(), Play.Schema(), Play.Spawn(), Play.Clear(), Play.Fps(), Play.Stats(), Play.Theme()")
```

Then iterate live:

```lua
Play.Api("Renderer")                                        -- allowed names
Play.Schema("Renderer.CreatePrimitive")                     -- payload schema
Play.Spawn("Box", { 1, 2, 1 }, { 0.2, 0.8, 0.3 }, { 2, 1, 0 })
Play.Fps(30)
Play.Stats().Frame.TickMilliseconds
Play.Clear()
```

`Play.Spawn` only works against a valid world and a renderer service present in
the game; a game that does not share `"Main"` fails with the script's own
message. `Play.Clear` must run in the same console context that spawned the
actors (the table lives there); detaching a mod does not erase it.

## 7. Troubleshooting checklist

- **`PermissionDenied`** — add the pattern to `Capabilities` (wildcards `*`,
  `?` over the full qualified name) or `Lumen.Mod.Grant` for the session; check
  with `Lumen.List` what the current context may call. Reload after editing
  `mod.toml`.
- **Mod state `Failed`** — `Lumen.Mod.List {}` shows `Problem`; a bad
  `mod.toml`, entry file mismatch, missing dependency, refused dependency or
  `OnLoad` error keeps the mod out. Fixing files triggers a reload.
- **Nothing visible after spawn** — check the shape/material request schema
  with `Lumen.Describe`, that the actor type name is registered by the game
  (`"StaticActor"` in the example), and that the renderer session is open.
- **Script killed by `BudgetExceeded`** — split work across frames or raise
  `ModInstructionBudget`/`ModMemoryBudgetBytes` in the configuration; remember
  `pcall` cannot swallow the budget error.
- **Empty array rejected** — `{}` is an empty **object**; pass a populated
  sequence for array fields.
- **Console line fails in a mod's context** — `Lumen.Mod.Detach {}` to return
  to the console context (or check the prompt `<Mod>:lua>`).
