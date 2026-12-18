---
name: Scripting and Console
description: Expose engine state to the developer console and to scripts (variable, command, service, object, actor type), and write a mod
---

Contracts live in `modules/Runtime.md` (bus, registrars, services), `modules/DevConsole.md` (console) and
`modules/Scripting.md` (languages, permissions, mods). This guide says which one to use and how.

## Choose the right door

| You have | Do this | Who can use it |
| --- | --- | --- |
| A service (request, command, event) | Nothing: a topic whose payloads are marshalable is scriptable | `call`, scripts |
| A value worth reading or changing live | A console **variable** | the console |
| An action typed by a developer | A console **command** | the console |
| A C++ type handed out by a service | `TObjectTraits<T>` | `call` (`#1`), scripts |
| A C++ actor others should spawn | An **actor type** | `World:Spawn` |
| Behaviour that belongs to a game, not the engine | A **mod** | the game |

Never write a list of bindings, a second value parser or a conversion by hand: `Script::ToValue` / `FromValue`
walk reflected structs, and the bus installs the codecs.

## Expose a service

Declare the topic under `Lumen::Topics` and let its provider own it (`Respond`, or `Advertise` for an event or a
command, so that it is listed before the first use). Check it from the console:

```text
script.api Renderer
call Renderer.CreatePrimitive {"Shape":"Box"}
```

A topic missing from `script.api` has a payload that is not default constructible or not marshalable (a raw pointer, a
factory). A field that cannot cross (`TSharedPtr<T>`) keeps its default and shows as native-only in the schema.

## Expose a variable or a command

From `OnStartImpl`, in the `.cpp` of the module (`Console/ConsoleRegistrar.hpp`). Without a console it has no effect;
everything is released when the module stops.

```cpp
FConsoleRegistrar Console{ GetProviderScope() };
LUMEN_TRY( Console.Variable( "Weather.Rain", "Rain intensity, 0 to 1.", this, &FWeatherModule::GetRain,
                             &FWeatherModule::SetRain ) );
LUMEN_TRY( Console.Command( "weather.strike", "Throws a lightning.", this, &FWeatherModule::OnStrike ) );
```

- Getter `TValue () const noexcept`; setter `Script::TScriptResult<void> ( const TValue & ) noexcept`, which refuses a bad
  value with `Script::MakeScriptFailure( Code, Message )`. Leave the setter out for a read-only variable.
- Handler `Script::TScriptResult<FString> ( const TArguments & ) noexcept`, where `TArguments` is a reflected struct
  (`FConsoleNoArguments` for none): `weather.strike Distance=200` or, by position, `weather.strike 200`.
- A variable backed by the configuration takes the **configuration path** as its name: one name for the command line
  and the console.
- A provider started before the plugins finds no console yet: register from a module composed after them, as
  `FEngineRuntimeSettingsModule` does.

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
type needs a `ConvertError` overload to `Script::FScriptError` or to `FRuntimeError`.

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

A mod is `<exe>/Mods/<Name>/` with `mod.toml` and `Main.lua`. `mod.new Rainbow` creates one from the template, and
saving a file reloads it. To ship one with a game, put its directory under the game's `Private/Mods/` (packaged
beside the executable, reconfigure after adding files); `Examples/PathTracingGame/Private/Mods/RainbowSpheres` is the
complete example.

```toml
Name = "Rainbow"
Capabilities = ["World.Find", "Renderer.Create*", "Console.RegisterScriptCommand"]
```

```lua
local World, Ball

function OnLoad ()
    World = Lumen.World.Find { Name = "Main" }
    local Mesh = {
        Geometry = Lumen.Renderer.CreatePrimitive { Shape = "Sphere", Size = { 1, 1, 1 } },
        Material = Lumen.Renderer.CreateMaterial { Surface = { BaseColor = { 1, 0.2, 0.2 } } },
    }
    Ball = World:Spawn("StaticActor", { Transform = Lumen.Maths.Translate(0, 1, 0), Mesh = Mesh })
    Lumen.Console.RegisterScriptCommand { Name = "pop", Help = "pop: removes the ball.", Run = function ()
        World:DestroyActor(Ball)
    end }
end
```

- `Capabilities` are patterns over the API names, **deny by default**. A refusal names the pattern that is missing;
  `mod.grant Rainbow World.*` adds one for the session, to try before editing the file.
- Hooks: `OnLoad`, `OnUpdate( DeltaTime )`, `OnUnload`. There is nothing to undo in `OnUnload`: commands, keys,
  subscriptions, actors and leases are given back by the engine.
- Each call has an instruction budget and the mod a memory budget: keep long work out of one call.

## Explore and debug from the console

`script.api [Name]` lists namespaces, functions, then a schema. `lua <text>` runs script in the console's own context,
`lua` alone stays in that mode until `.exit`, `mod.attach Rainbow` moves it inside the mod, `mod.list` gives the states
and the problems.

## Test it

- A module that registers console state: `Tests::FConsoleStub` (`Source/Runtime/Tests/Functional/Console/ConsoleStub.hpp`).
- A service by name: follow `Source/Runtime/Tests/Functional/Engine/ScriptBridgeTests.cpp`.
- A script against the real providers: follow `Source/Scripting/Tests/Integration/Scripting/ModSessionTests.cpp`.
