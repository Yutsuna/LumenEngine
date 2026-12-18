# Module: DevConsole

- **Type:** `Plugin` (static library linked whole into the games listing it in `Plugins`;
  `Source/DevConsole/meson.build`). No `Public/` directory: nothing links against it.
- **Depends:** Core and Runtime.
- **Status:** built. Option `enable_console` (`meson.options`, default true) adds it to
  `ModuleNames` (`Source/meson.build`) and to `LumenGameDefinition`'s `Plugins`
  (`Scripts/Meson/meson.build`); with `false` no game links it and the registrations of other modules
  are inert.
- **Role:** the headless provider of the developer console contract
  (`Runtime/Public/Services/ConsoleService.hpp`): it answers `Console.RegisterVariable`,
  `RegisterCommand` and `Execute`, drops what a module registered on `Console.UnregisterOwner`, and
  publishes `Console.Output` lines. It draws nothing and reads no key: a view (a later story) subscribes
  to `Output` and sends lines to `Execute`. Started by `FEngineRuntime` after the engine providers and
  before the game's modules.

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

## Private surface (`Source/DevConsole/Private/`)

- `DevConsoleModule.hpp/.cpp`: `FDevConsoleModule`, registered with `LUMEN_REGISTER_ENGINE_PLUGIN`.
  Two constructors: the engine one, and one taking the `Filesystem::IFileSystem` used by `exec` and the
  history (tests inject `FMemoryFileSystem`). `Execute` records the line in the history, publishes it as
  an `Input` line, then each answer as a `Result` line (split on `\n`) or the failure as an `Error` line,
  and returns the joined answers or the `FScriptError`. A `Frame.Input` subscription drains the log queue
  into `Log` lines. `Console.Complete` answers `FConsoleInterpreter::Complete`, and `Console.PromptChanged` is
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

## Tests (`Source/DevConsole/Tests/Functional/Console/`)

`ConsoleInputModeTests.cpp` (a raw command takes the line as written and must start it, the mode routes lines until
`.exit`, the prompt follows, the mode ends with the owner, Tab on names and on the command's text), tokenizer,
completion, history (memory filesystem for loading, a temporary real file for the write),
log sink (order, overflow count, UTF-8 truncation), handle table (stash, nested, resolve, stale names),
`RuntimeSettingsTests.cpp` (a real headless `FEngineRuntime` with this plugin composed: the loop variables
read and set through `Console.Execute`, refusals, `stat`, `quit` ending the run, the live frame-rate cap
holding, no console without effect), and `DevConsoleModuleTests.cpp`: the module on a headless bus with a client module and a caller that
sends `Console.Execute` the way a view would: variables, cheats, commands, suggestions, statements,
published lines, `clear`, log relay on the next frame, collisions, release on owner stop, disabled
config, builtins, `exec`, `call` on a test topic.

## Known limits

- The plugin starts after the engine providers: a provider registering variables during its own start
  finds no console yet and registers nothing. The Runtime's own settings avoid it by living in a module
  composed after the plugins (`modules/Runtime.md`, `FEngineRuntimeSettingsModule`); do the same.
- No view yet: the drop-down overlay, key toggle and input capture are later stories. The prompt and the Tab
  completions are on the bus (`Console.PromptChanged`, `Console.Complete`) for that view to use; Shift+Enter
  accumulating a multi-line chunk is the view's job (it sends the joined text as one line).
