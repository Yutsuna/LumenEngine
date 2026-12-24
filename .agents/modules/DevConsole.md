# Module: DevConsole

- **Type:** `Plugin` (static library linked whole into the games listing it in `Plugins`;
  `Source/DevConsole/meson.build`). No `Public/` directory: nothing links against it.
- **Depends:** Core, Runtime, `UI` (the view) and `Scripting` (the REPL). `enable_console` requires
  `enable_script_bridge`; the incompatible combination is a configure error.
- **Status:** built. Option `enable_console` (`meson.options`, default true) adds the module to
  `ModuleNames` after `Scripting` and to `LumenGameDefinition`'s `Plugins`.
- **Role:** the developer console, as two engine modules that share the topics of
  `Runtime/Public/Services/ConsoleService.hpp`:
  - the **provider** (`FDevConsoleModule`, plugin `DevConsole`) answers `Console.Execute`, `Complete`,
    `History` and `SetTheme`, publishes `Console.Output`, and advertises the retained `PromptChanged` and
    `ThemeChanged` state. It owns no command or variable registry;
  - the **view** (`FConsoleViewModule`, plugin `DevConsoleView`) is the drop-down curtain: it edits Lua,
    sends it to `Execute`, follows `ThemeChanged` and draws what `Output` says.

  `Scripting` starts before `DevConsole` through their plugin dependency. The provider also works headless.

## Lua input

Every non-blank submission is evaluated directly by `Scripting.Execute` with `bAsExpression=true`; there is
no `lua` prefix and no text command interpreter. The persistent console context keeps definitions between
lines. An expression prints its value, a statement prints nothing, and several returned values print as an
array. Strings print raw, containers as indented JSON. A syntax/runtime error becomes an `Error` output line
and the `FScriptError` result of `Console.Execute`.

`print(...)` writes immediately to `Console.Output` as `Result`. The generated `Lumen.*` API is the only
engine surface: ordinary bus topics become functions automatically. There are no console builtins such as
`echo`, `help`, `get`, `call`, `quit` or `mod.*`, and no compatibility aliases. Examples:

```lua
1 + 2
print("hello")
Lumen.Console.Clear {}
Lumen.Console.SetTheme { Theme = "Latte" }
Lumen.Runtime.SetLoopSettings { MaxFrameRate = 60, MaxFrameTime = 0.1 }
Lumen.Engine.ExitRequested {}
```

`Console.Complete` delegates the whole text to `Scripting.Complete`, which completes the `Lumen` root,
namespaces and functions with the permissions of the current target. The prompt is `lua>` by default and
`<Mod>:lua>` while a mod is attached; `PromptChanged` follows `Scripting.AttachedModChanged` and each line.
Nested executions are bounded. The view and the log sink are unchanged by script execution.

## Configuration

`[PluginConfigs.DevConsole]` or `--PluginConfigs.DevConsole.<Field>=<value>`
(`Private/DevConsoleConfig.hpp`, read with `ReadPluginConfig`; unknown keys are errors):

| Field | Default | Meaning |
| --- | --- | --- |
| `bEnabled` | `true` | `false`: the provider answers nothing. |
| `HistoryLines` | `256` | Executed lines kept for `Console.History`; `0` keeps none. |
| `LogQueueCapacity` | `1024` | Log messages waiting for the next frame; the excess is dropped and counted. |
| `HistoryFile` | empty | Where the history is kept between runs (loaded at start, saved at stop); empty keeps it in memory. |
| `Theme` | `Latte` | Initial Catppuccin flavor of the view: `Latte`, `Frappe`, `Macchiato` or `Mocha` (case-insensitive; an unknown name fails the start). `Console.SetTheme` changes it live. |
| `ToggleKeys` | `["GraveAccent"]` | Keys that open and close the view, by **physical** position: the key above Tab on any layout (`²` in AZERTY, `` ` `` in QWERTY). |
| `ScrollbackLines` | `2048` | Output lines the view keeps; the oldest go first. |

## Private surface (`Source/DevConsole/Private/`)

- `DevConsoleModule.hpp/.cpp`: `FDevConsoleModule`, registered with `LUMEN_REGISTER_ENGINE_PLUGIN`.
  The engine constructor uses the default filesystem; the test constructor injects the filesystem used by
  history. `Execute` records and publishes the input, requests `Scripting.Execute`, formats returned values
  and publishes output/errors. `Complete` and the prompt come from the same REPL. `SetTheme` validates
  the requested `EConsoleTheme`, publishes the retained `ThemeChanged` event and returns the applied
  flavor; an unknown name or out-of-range value is a `Script::FScriptError`. A `Frame.Input`
  subscription drains the log queue into `Log` lines. The log sink is attached last at start and detached
  first at stop.
- `Console/ConsoleCompletion`: case-insensitive, de-duplicated, sorted prefix completion used by the view.
- `Console/ConsoleHistory`: bounded list of lines; `Load`/`Save` through an injected `IFileSystem`
  (a missing file is an empty history; lines holding a line break are not saved).
- `Console/ConsoleLogSink`: an `ILogSink` feeding a `Thread::TMPSCQueue<FConsoleLogLine>` (fixed 512
  bytes, truncated on a UTF-8 boundary, no allocation); `TakeDroppedCount` reports overflow.
- `Console/ConsoleFormat`: `FormatConsoleValue` (strings raw, containers as indented JSON).

## The view (`Source/DevConsole/Private/View/`)

`FConsoleViewModule` only wires the pieces below; each of them is pure and tested alone.

- **Opening:** a key of `ToggleKeys` (physical, not repeated) or `Console.Toggle`. Open, it holds the keyboard
  (`CaptureInput`) and gives it back on close; `Console.VisibilityChanged` follows. The character the toggle key
  types is swallowed, so no `²` lands in the line.
- **Cost when closed:** nothing is built before the first opening; the overlay layer (`Console`) is submitted only
  when something changed and removed once the curtain is up. Without a font the failure is logged once and the
  view never opens: the console stays headless.
- `ConsoleCurtain`: open or not, and how far down during the travel (0.12 s).
- `ConsoleLineEditor`: UTF-32 text and caret, several lines, word moves.
- `ConsoleHistoryBrowser`: the walk through `Console.History`, from and back to the line being typed.
- `ConsoleCompletionBrowser`: the walk through the candidates Tab listed, wrapping at both ends; any edit ends it.
- `ConsoleScrollback`: bounded ring of output lines wrapped to a grid; scrolled up, the rows on screen stay put
  while new lines arrive.
- `ConsoleTextLayout`: counting cells and wrapping UTF-8 text.
- `ConsoleStyle`: maps a `UI::FColorTheme` to the console's color roles (`FConsoleTheme`) and groups the layout
  metrics (`FConsoleMetrics`: curtain share, margins, caret and scroll-bar widths, suggestion box);
  `MakeConsoleStyle` defaults to `UI::Themes::CatppuccinMocha`. `ConsoleViewModule` resolves the current
  `Theme` flavor to a built-in theme: the configured initial value, updated live by `ThemeChanged` (the
  painter swaps its style without refetching the font; a closed view uses the new flavor at its next opening).
- `ConsolePainter`: lays the scene out with `UI::FOverlayBuilder` (output, scroll bar, input line, caret,
  suggestions) over 40 % of the logical window, using the logical metrics of its `FConsoleStyle` (vertical
  curtain and input gradients as single quads, accent-to-secondary edge). The suggestion box shows the candidate
  the cycle is on inverted and follows it when there are more than `MaxSuggestionRows` candidates. It contains
  layout only. The view follows `Window.Metrics`: an open console reacquires the font and rebuilds the painter
  when content scale changes, while a closed console stays lazy and rebuilds on its next opening.

| Key | Effect |
| --- | --- |
| Enter / Shift+Enter | Run the text / start a new line of it |
| Tab / Shift+Tab | Complete as far as the candidates agree, list them, then cycle the text through the candidates (backwards with Shift) |
| Up / Down | Previous or next line of the text, then of the history |
| Page Up / Page Down, wheel | Scroll the output |
| Left / Right, Home / End, Ctrl+Left / Ctrl+Right | Move by character, line, word |
| Ctrl+L / Ctrl+C | Clear the output / the text typed |
| Escape | Close |

## Tests (`Source/DevConsole/Tests/Functional/`)

`View/`: one suite per piece of the view (including `ConsoleCompletionBrowserTests.cpp`), `ConsoleStyleTests.cpp`
(theme role mapping, default style, every flavor), and `ConsoleViewModuleTests.cpp`, the view on a headless bus
against a played console, overlay and input.

`Console/`: history, log sink and completion unit tests; `RuntimeSettingsTests.cpp` drives the loop settings and
the `Lumen.Debug` requests of the real Runtime through Lua and checks the services remain available without a
console. `DevConsoleModuleTests.cpp` composes the real Scripting and DevConsole providers: direct expressions
and statements, persistent state, multiple values, tables, `print`, errors that run once, generated API calls, history, prompt, completion, `Clear`,
`SetTheme` (startup value, live switch, rejected name and out-of-range value, `ThemeChanged` retention), log
relay, absence of legacy builtins and disabled configuration.

## Known limits

- `enable_console=true` with `enable_script_bridge=false` is rejected at configure time: there is no fallback
  interpreter.
- A multi-line editor submission is one Lua chunk. Expression-first evaluation follows the Lua backend: it
  tries `return <text>` and falls back on statements; a failing call runs once.
