---
name: Scripting and Console
description: Expose engine services, objects and actor types to Lua, write a mod, and use the Lua-only developer console
---

Contracts live in `modules/Runtime.md` (bus and services), `modules/DevConsole.md` (console) and
`modules/Scripting.md` (languages, permissions, REPL, mods). This guide says which one to use and how.

## Choose the right door

| You have | Do this | Who can use it |
| --- | --- | --- |
| A service (request, command, event) | Nothing: a topic whose payloads are marshalable is scriptable | native modules, Lua |
| A value worth reading or changing live | A typed request or command service | native modules, Lua |
| An action a developer performs | The same service, called from the console | the developer |
| A C++ type handed out by a service | `TObjectTraits<T>` | Lua objects |
| A C++ actor others should spawn | An **actor type** | `World:Spawn` |
| Behaviour that belongs to a game, not the engine | A **mod** | the game |

Never write a list of bindings, a second value parser, a console command registry or a conversion by hand:
`Script::ToValue` / `FromValue` walk reflected structs, and the bus installs the codecs.

## Expose a service

Declare the topic under `Lumen::Topics` and let its provider own it (`Respond`, or `Advertise` for an event or a
command, so that it is listed before the first use). Check it directly from the Lua console:

```lua
Lumen.List("Renderer")
Lumen.Renderer.CreatePrimitive { Shape = "Box" }
Lumen.Describe("Renderer.CreatePrimitive")
```

A topic missing from `Lumen.List` has a payload that is not default constructible or not marshalable (a raw pointer, a
factory). A field that cannot cross (`TSharedPtr<T>`) keeps its default and shows as native-only in the schema.

For live state, use a getter request and a setter request/command with reflected payloads. For example,
`Runtime.GetLoopSettings` and `Runtime.SetLoopSettings` expose live loop state, and
`Debug.GetStats` returns structured statistics. A number worth watching needs no request of its own: publish it with
`Debug.SetStat` (`modules/Runtime.md`). Services exist with or without the console plugin.
Commands are fire-and-forget; use a request when the caller needs validation errors, as with
`Renderer.SetTechnique`.

When the state has many fields, the setter takes a `Parser::TPatch<T>`, as `Renderer.SetSettings` does: a script names
only what it changes, a typo fails before the request leaves, and the schema shows every field of `T` as optional. The
provider applies the patch over the current value, validates the whole result and replies with it:

```cpp
LUMEN_EXPECT( Settings, InPatch.ApplyTo( Renderer.GetSettings() ) );
LUMEN_TRY( Renderer.RequestSettings( Settings ) );
return Settings;
```

```lua
Lumen.Renderer.SetSettings { PathTracing = { MaxBounces = 4, Denoise = { PassCount = 2 } } }
```

## Expose an object

Next to the type, so that every translation unit that sees it sees the traits. The type is default constructible and
copyable: a lease, whose last copy releases the resource.

```cpp
template <> struct TObjectTraits<Lumen::FWeatherHandle>
{
    static constexpr FStringView Name = "Weather";

    static constexpr TArray<FMethod, 2ULL> Methods{
        MakeMethod<Lumen::FWeatherHandle, &Lumen::FWeatherHandle::IsValid>( "IsValid" ),
        MakeMethod<Lumen::FWeatherHandle, &Lumen::FWeatherHandle::Reset>( "Reset" ),
    };
};
```

Arguments and return values go through the same marshaling; a `TExpected` error becomes a script error, for which its
type needs a `ConvertError` overload to `Script::FScriptError` or to `FRuntimeError`. Lua garbage collection and
context destruction release objects; there is no textual handle table to maintain.

## Expose an actor type

```cpp
LUMEN_TRY( FActorTypeRegistrar{ GetProviderScope() }.Register<ALanternActor, FLanternArguments>( "Lantern" ) );
```

`FLanternArguments` is the reflected struct the constructor takes (leave it out when there is none):
`World:Spawn("Lantern", { Arguments = { Radius = 2 } })`. The messages listed in `ALanternActor::Messages` can be
posted by name: `Lantern:Post("Light", { Power = 3 })`.

## Open the world of a game to mods

```cpp
LUMEN_TRY( RegisterWithProvider( Topics::World::Share, FWorldShare{ .Name = "Main", .World = World },
                                 Topics::World::UnregisterOwner, EBusTopicNeed::Required ) );
```

`World.Find` then gives any module or mod a control over it, as a guest: what it spawns is destroyed when it stops, and
it cannot close the world.

## Write a mod

A mod is `<Game>.resources/Mods/<Name>/`, beside the executable, with `mod.toml` and `Main.lua`. `Lumen.Mod.New { Name = "Rainbow" }` creates one
from the template, and saving a file reloads it. To ship one with a game, put its directory under the game's
`Private/Mods/` (packaged beside the executable, reconfigure after adding files);
`Examples/PathTracingGame/Private/Mods/PathTracingProps` is the complete example;
`skills/lua-modding.md` is the mod-author guide (Std API walkthrough and dev-console playground).

```toml
Name = "Rainbow"
Capabilities = ["World.Find", "Renderer.Create*"]
```

```lua
local World, Ball

function OnLoad ()
    World = Lumen.World.Find { Name = "Main" }
    local Mesh = {
        Geometry = Lumen.Renderer.CreatePrimitive { Shape = "Sphere", Size = { 1, 1, 1 } },
        Material = Lumen.Renderer.CreateMaterial { Surface = { BaseColor = { 1, 0.2, 0.2 } } },
    }
    Ball = World:Spawn("StaticActor", { Transform = Lumen.Maths.Translate { 0, 1, 0 }, Mesh = Mesh })
end

function Pop ()
    World:DestroyActor(Ball)
end
```

Call the function from the console inside the mod's context:

```lua
Lumen.Mod.Attach { Name = "Rainbow" }
Pop()
Lumen.Mod.Detach {}
```

- `Capabilities` are patterns over API names, **deny by default**. A refusal names the missing pattern;
  `Lumen.Mod.Grant { Name = "Rainbow", Pattern = "World.*" }` adds one for the session.
- Hooks are `OnLoad`, `OnUpdate( DeltaTime )`, `OnUnload`. There is nothing to undo in `OnUnload`: keys,
  subscriptions, actors and leases are given back by the engine. A mod registers no console command.
- Each call has an instruction budget and the mod a memory budget: keep long work out of one call.

## Explore and debug from the console

Every line is Lua; there is no prefix and no builtin command set. `Lumen.List( [Namespace] )` lists namespaces or
functions, `Lumen.Describe( "Namespace.Function" )` returns a schema, and `Lumen.Scripting.ListLanguages {}`
returns the registered languages. `Lumen.Mod.List {}` returns structured mod states and discovery issues.
`Lumen.Scripting.RunFile { File = "path/to/script.lua" }` runs a file in the current target.

## Tune the image from the console

The two techniques share one table of settings. Names, defaults, ranges and the cost of each change are in
`modules/Renderer.md`; a console call changes the running session and is never written to the configuration.

```lua
Lumen.Renderer.SetTechnique { Technique = "Raster" }                                -- or "PathTracing"
Lumen.Renderer.SetSettings { AntiAliasing = { Method = "MSAA", Samples = 8 } }      -- "None", "FXAA", "MSAA", "TAA"
Lumen.Renderer.SetSettings { PathTracing = { MaxBounces = 4, Denoise = { PassCount = 2 } } }
return Lumen.Renderer.GetSettings {}.ActiveAntiAliasing                             -- the method the last image used
```

- `SetTechnique` works when the session allows both (`FRenderSessionDesc::AllowedTechniques`).
- `AntiAliasing.Method` is what was asked, `ActiveAntiAliasing` what was applied: the path tracer applies `FXAA` only, and
  keeps the other choices for when the raster technique is back.
- A value that is refused names the setting and its range, or the maximum of the GPU, and changes nothing:
  `AntiAliasing.Samples` accepts 2, 4, 8 and 16, and 3 is an error.

## Test it

- A service: follow `Source/Runtime/Tests/Functional/Engine/ScriptBridgeTests.cpp`.
- REPL and mod topics: follow `Source/Scripting/Tests/Functional/Scripting/ScriptReplTests.cpp` and
  `ModManagerTests.cpp`.
- A script against the real providers and direct mod-function calls: follow
  `Source/DevConsole/Tests/Integration/Console/ModSessionTests.cpp`.
