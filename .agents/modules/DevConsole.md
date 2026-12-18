# Module: DevConsole

- **Type:** `Plugin` (static library linked whole into the games listing it in `Plugins`;
  `Source/DevConsole/meson.build`). No `Public/` directory: nothing links against it.
- **Depends:** Core, Runtime and `UI` (the font atlas and the overlay layer of the view).
- **Status:** built. Option `enable_console` (`meson.options`, default true) adds it to
  `ModuleNames` (`Source/meson.build`) and to `LumenGameDefinition`'s `Plugins`
  (`Scripts/Meson/meson.build`); with `false` no game links it and the registrations of other modules
  are inert.
- **Role:** the developer console, as two engine modules that only share the topics of
  `Runtime/Public/Services/ConsoleService.hpp`:
  - the **provider** (`FDevConsoleModule`, plugin `DevConsole`) answers `Console.RegisterVariable`,
    `RegisterCommand`, `RegisterScriptCommand`, `Execute`, `Complete` and `History`, drops what a module
    registered on `Console.UnregisterOwner`, and publishes `Console.Output` lines. It draws nothing and
    reads no key: it works the same headless;
  - the **view** (`FConsoleViewModule`, plugin `DevConsoleView`) is the drop-down curtain: it opens with
    a key, edits a line, sends it to `Execute` and draws what `Output` says.

  Both are started by `FEngineRuntime` after the engine providers and before the game's modules.

## Configuration

`[PluginConfigs.DevConsole]` or `--PluginConfigs.DevConsole.<Field>=<value>`
(`Private/DevConsoleConfig.hpp`, read with `ReadPluginConfig`; unknown keys are errors):

| Field | Default | Meaning |
| --- | --- | --- |
| `bEnabled` | `true` | `false`: the provider answers nothing and every registration degrades to a no-op. |
| `bShowCheats` | `false` | Variables and commands flagged `EConsoleFlags::Cheat` are usable (otherwise `PermissionDenied`). |
| `HistoryLines` | `256` | Executed lines kept for `history`; `0` keeps none. |
| `LogQueueCapacity` | `1024` | Log messages waiting for the next frame; the excess is dropped and counted. |
| `HistoryFile` | empty | Where the history is kept between runs (loaded at start, saved at stop); empty keeps it in memory. |
| `Theme` | `Mocha` | Catppuccin flavor of the view: `Latte`, `Frappe`, `Macchiato` or `Mocha` (case-insensitive; an unknown name fails the start). |
| `ToggleKeys` | `["GraveAccent"]` | Keys that open and close the view, by **physical** position: the key above Tab on any layout (`²` in AZERTY, `` ` `` in QWERTY). |
| `ScrollbackLines` | `2048` | Output lines the view keeps; the oldest go first. |

## Private surface (`Source/DevConsole/Private/`)

- `DevConsoleModule.hpp/.cpp`: `FDevConsoleModule`, registered with `LUMEN_REGISTER_ENGINE_PLUGIN`.
  Two constructors: the engine one, and one taking the `Filesystem::IFileSystem` used by `exec` and the
  history (tests inject `FMemoryFileSystem`). `Execute` records the line in the history, publishes it as
  an `Input` line, then each answer as a `Result` line (split on `\n`) or the failure as an `Error` line,
  and returns the joined answers or the `FScriptError`. `Console.RegisterScriptCommand` registers a command whose
  handler is a script function (one value per argument typed, the returned value is printed). A `Frame.Input`
  subscription drains the log queue into `Log` lines. `Console.Complete` answers `FConsoleInterpreter::Complete`, and `Console.PromptChanged` is
  published (only when it changes) after each line and when the owner of the input mode's command is released. The log sink is attached last at start and detached first at stop.
- `Console/ConsoleTokenizer`: `TokenizeConsoleLine`, built on `FTextScanner`: whitespace-separated
  tokens, `"..."` with `\" \\ \n \t`, `;` between statements, a token starting with `{` or `[` captured
  verbatim up to its balanced close (JSON strings respected). Unterminated quotes or literals are
  `InvalidArguments` naming the column.
- `Console/ConsoleCompletion`: `CompleteConsolePrefix` (case-insensitive, de-duplicated, sorted).
- `Console/ConsoleHistory`: bounded list of lines; `Load`/`Save` through an injected `IFileSystem`
  (a missing file is an empty history; lines holding a line break are not saved).
- `Console/ConsoleLogSink`: an `ILogSink` feeding a `Thread::TMPSCQueue<FConsoleLogLine>` (fixed 512
  bytes, truncated on a UTF-8 boundary, no allocation); `TakeDroppedCount` reports overflow.
- `Console/ConsoleHandles`: `FConsoleHandleTable` over `TSlotStorage<FValue>`. `Stash` replaces every
  script object of a value, at any depth, by a `#<n>` (`#<n>.<generation>` once a slot is reused) string;
  `Resolve` turns such strings back into the stored objects in a payload; stale names stay plain text.
- `Console/ConsoleRegistry`: two `TOwnedRegistry` (variables, commands) sharing one case-insensitive
  namespace; a collision names both owners; `ReleaseOwner`, dispatch scopes that tombstone releases
  made while a line runs.
- `Console/ConsoleInterpreter`: one line: statements run in order, the first failure stops the line.
  A name is a command, else a variable (`Name` reads; `Name value` binds like a command argument: text
  first, so string variables keep `"123"` or `true` as text and scalars coerce, with `{...}`/`[...]`
  retried as literals for structured variables), else `UnknownName` with prefix suggestions. Nesting
  (`exec` inside `exec`) is bounded (`Rejected`). A **RawLine command** (`EConsoleFlags::RawLine`, a script
  chunk) is recognised before tokenizing, when it starts the line: it gets the rest of the line as written, one
  argument, so `;`, quotes and `x=1` are script, not console syntax (after a `;` it is refused: it must start the
  line). Typed alone, if it has a `GetPrompt`, it enters the **input mode**: each following line is that command's
  text, the prompt is `GetPrompt` (read after each line), `.exit` leaves, and the mode ends by itself when its
  command is released (the owner stopped). `Complete( Line )` gives whole replacement lines: command and variable
  names, the enumerators of a variable that lists them, or what the raw command (or the mode's command) completes.
- `Console/ConsoleFormat`: `FormatConsoleValue` (strings raw, containers as indented JSON).
- `Console/ConsoleTopics`: `FindConsoleTopic` over `FEngineBus::ListScriptTopics` (exact, then any case).
- `Console/Commands/`: the builtins, each group registered through the ordinary `FConsoleRegistrar`
  with the module as owner: `help`/`list` (introspection, topic schemas included), `get`/`set`
  (variables, else the engine configuration document; a configuration path answers `RequiresRestart`
  naming `--<path>=<value>`), `call`/`handles`/`release` (any scriptable bus topic by name; objects in a
  reply become `#n`, reusable in a later payload), `echo`/`clear`/`history`/`exec`. `echo` takes one
  (quoted) argument: commands have no variadic form.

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
- `ConsoleScrollback`: bounded ring of output lines wrapped to a grid; scrolled up, the rows on screen stay put
  while new lines arrive.
- `ConsoleTextLayout`: counting cells and wrapping UTF-8 text.
- `ConsoleStyle`: maps a `UI::FColorTheme` to the console's color roles (`FConsoleTheme`) and groups the layout
  metrics (`FConsoleMetrics`: curtain share, margins, caret and scroll-bar widths, suggestion box);
  `MakeConsoleStyle` defaults to `UI::Themes::CatppuccinMocha`. `ConsoleViewModule` resolves the configured
  `Theme` flavor to a built-in theme.
- `ConsolePainter`: lays the scene out with `UI::FOverlayBuilder` (output, scroll bar, input line, caret,
  suggestions) over 40 % of the logical window, using the logical metrics of its `FConsoleStyle` (vertical
  curtain and input gradients as single quads, accent-to-secondary edge). It contains layout only. The view follows
  `Window.Metrics`: an open console reacquires the font and rebuilds the painter when content scale changes, while a
  closed console stays lazy and rebuilds on its next opening.

| Key | Effect |
| --- | --- |
| Enter / Shift+Enter | Run the text / start a new line of it |
| Tab | Complete as far as the candidates agree, or list them |
| Up / Down | Previous or next line of the text, then of the history |
| Page Up / Page Down, wheel | Scroll the output |
| Left / Right, Home / End, Ctrl+Left / Ctrl+Right | Move by character, line, word |
| Ctrl+L / Ctrl+C | Clear the output / the text typed |
| Escape | Close |

## Tests (`Source/DevConsole/Tests/Functional/`)

`View/`: one suite per piece of the view, `ConsoleStyleTests.cpp` (theme role mapping, default style, every
flavor), and `ConsoleViewModuleTests.cpp`, the view on a headless bus against a played console, overlay and input
(toggle and swallowed text, capture taken and given back, every key above, layer submitted and removed, no font,
configured theme and rejected unknown flavor, open/closed behavior across content-scale changes).

`Console/`: `ConsoleInputModeTests.cpp` (a raw command takes the line as written and must start it, the mode routes lines until
`.exit`, the prompt follows, the mode ends with the owner, Tab on names and on the command's text), tokenizer,
completion, history (memory filesystem for loading, a temporary real file for the write),
log sink (order, overflow count, UTF-8 truncation), handle table (stash, nested, resolve, stale names),
`RuntimeSettingsTests.cpp` (a real headless `FEngineRuntime` with this plugin composed: the loop variables
read and set through `Console.Execute`, refusals, `stat`, `quit` ending the run, the live frame-rate cap
holding, no console without effect), and `DevConsoleModuleTests.cpp`: the module on a headless bus with a client module and a caller that
sends `Console.Execute` the way a view would: variables, cheats, commands, suggestions, statements,
published lines, `clear`, log relay on the next frame, collisions, release on owner stop, disabled
config, builtins, `exec`, `call` on a test topic, `History`, script commands (arguments, errors, release).

## Known limits

- The plugin starts after the engine providers: a provider registering variables during its own start
  finds no console yet and registers nothing. The Runtime's own settings avoid it by living in a module
  composed after the plugins (`modules/Runtime.md`, `FEngineRuntimeSettingsModule`); do the same.
- A text of several lines runs as one `Execute`: for ordinary commands a line break separates statements like `;`,
  for a RawLine command it is part of the script.
