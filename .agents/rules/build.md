# Build rules

## Commands

All commands run inside the active **repository-local** toolchain; `.envrc`
wires it automatically via direnv. Linux/macOS use the Nix devshell, Windows
uses the portable MSYS2 UCRT64 under `.win-env/` (see
`skills/windows-workflow.md`). CI invokes the toolchain explicitly per job
(`.github/workflows/Ci.yml`: `nix develop` on Linux below, `Setup.ps1` on
Windows further below):

```sh
nix develop --command meson setup Build     # first configure; Build/ is gitignored
nix develop --command meson compile -C Build
nix develop --command meson test -C Build
```

On Windows, either rely on direnv auto-load or prefix each command with the
setup script so no global tool can be picked up:

```powershell
.\Scripts\Windows\Setup.ps1 -Command "meson setup Build"
.\Scripts\Windows\Setup.ps1 -Command "meson compile -C Build"
.\Scripts\Windows\Setup.ps1 -Command "meson test -C Build"
```

**Up to three build trees: compile every configured tree at the end of a task:**

| Tree | Config |
| --- | --- |
| `Build` | Debug, ASan+UBSan when available (`b_sanitize=address,undefined`) |
| `Build-Release` | Release, `-O3`, benchmarks enabled |
| `Build-TSAN` | Debug, TSan when available (`b_sanitize=thread`) |

`Scripts/Windows/BuildMeson.ps1` probes sanitizer runtimes: without a TSan
runtime it skips `Build-TSAN` (MSYS2 UCRT64 GCC ships none), and without
ASan/UBSan it configures `Build` as plain Debug. `Scripts/Linux/BuildMeson.bash`
runs in the Linux/Nix devshell, where all runtimes exist, and builds all three.

Release-only failures happen (e.g. GCC `-Warray-bounds` false positives that
only fire at `-O3` through speculative devirtualization): never declare a task
done on the debug build alone.

Focused verification:

```sh
meson test -C Build --suite Scene           # one module's suite (suite name = module name)
meson test -C Build SceneTests              # one named test target
./Build/Source/Meson/Tests/SceneTests       # test binary directly (filter = argv[1])
```

**Gotcha: reconfigure after source changes:** `Private/`, `Tests/`, and
`Benchmarks/` sources are discovered at configure time by
`Scripts/Meson/MesonRGlobSourceFiles.py`
(`Source/Meson/{Private,Tests,Benchmarks}/meson.build`). After adding,
deleting, or renaming any `.cpp`, reconfigure. How those declarations are
written (module keys, target types, discovery) is documented in
`skills/meson-build-customization.md`.

**Prefer reconfiguring via `Scripts/Linux/BuildMeson.bash`** (or
`Scripts/Windows/BuildMeson.ps1` on Windows).
It configures the build trees in one shot with the correct settings
(`--native-file`, buildtype, and sanitizer flags); on Windows it probes
sanitizer runtimes, skips `Build-TSAN` when TSan is missing and configures
`Build` as plain Debug when ASan/UBSan is missing, so no configured tree is
stale:

```sh
Scripts/Linux/BuildMeson.bash
```

`Scripts/Windows/BuildMeson.ps1` is the Windows equivalent. Both scripts call a bare
`meson` from `PATH`, so run them only from an activated local environment
(direnv or a `Scripts/Windows/Setup.ps1` dev shell), never from a plain shell.

The script runs `meson setup` for the available trees in parallel (`Build`,
`Build-Release`, and `Build-TSAN` where supported), adding `--reconfigure`
only to trees that already have a `build.ninja`. Only fall back to a manual reconfigure (e.g.
`meson setup Build --reconfigure`) when you intentionally want to touch a
single tree or need different flags. On a **fresh, unconfigured** tree, drop
`--reconfigure` (the scripts add it only to trees that already have a
`build.ninja`); configure once, then use the script for later reconfigures.

**Hard rule (learned the hard way):** never hand-run `meson setup <tree> --reconfigure`
as the routine refresh, and never wrap it in ad-hoc one-off commands: reconfiguring
is the scripts' job, from an activated environment. A manual reconfigure is only for
intentionally touching one tree with different flags.

## Toolchain (do not assume defaults)

- Compiler **GCC 16**, C++ **26**, C **23**, `-freflection` passed
  project-wide (`meson.build`). Meson >= 1.10. The GCC 16 pin lives in the
  Nix layer (`gcc16` in `Scripts/Linux/Nix/deps.nix`, `gcc16Stdenv` in `Scripts/Linux/Nix/package.nix`);
  `Scripts/Meson/Native.ini` wraps those compilers with `ccache` (`ccache gcc` /
  `ccache g++`). Do not assume that pin applies on Windows.
- Windows toolchain: MSYS2 UCRT64 GCC/packages from
  `Scripts/Windows/LumenDeps/Private/Deps.ps1`, installed into gitignored `.win-env/`
  by `Scripts/Windows/Setup.ps1`. Its env variables are mirrored by the Windows branch
  of `.envrc`; keep the two in sync.
- clangd cannot parse reflection code; `.clangd` strips `-freflection` for
  tooling. Don't "fix" that config by adding it back.
- `meson.options`: `enable_testing`, `enable_benchmarking`,
  `enable_script_bridge` (default true; `false` installs no bus codecs and builds and links no `Scripting` plugin
  (the Lua language is part of it)), `enable_console` (default true; `false` builds and links no `DevConsole` plugin;
  `true` requires `enable_script_bridge=true` because every console line is evaluated through Scripting),
  `enable_lto` (declared, release-oriented, default false: but **no meson
  file consumes it yet**, so `-Denable_lto` currently changes nothing; see
  `skills/meson-build-customization.md`).
- The project default is `b_ndebug=if-release`: `LUMEN_ASSERT` traps in Debug
  and compiles out in Release. Keep Debug assertion-enabled when testing
  preconditions.
- Nix devshell (Linux/macOS; `Scripts/Linux/Nix/shell.nix`, `Scripts/Linux/Nix/deps.nix`): GCC, Meson, Ninja, SDL3,
  FreeType, Lua 5.5, Vulkan loader/headers, clang-tools, shaderc, spirv-tools and spirv-cross;
  exports `LD_LIBRARY_PATH`, sets `VK_LAYER_PATH` to validation layers, links
  with `mold`. Shader tooling is available there; no shader generation target
  exists yet.

## Warnings behave like errors

`Source/Meson/meson.build` defines `ALL_WARNINGS` (`warning_level=0` +
explicit flags), including `-Werror`, `-Wconversion`, `-Wsign-conversion`,
`-Wold-style-cast`, `-Wshadow`, `-Wdouble-promotion`. Code must be
warning-clean or the build fails. `-Og` is injected at `optimization=0` to
silence a glibc `_FORTIFY_SOURCE` warning.

Any target built outside the module system will not receive these flags:
put everything through module definitions (`Source/Meson/`).
See `skills/meson-build-customization.md` for the declarative wiring that
applies them.
