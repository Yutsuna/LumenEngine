---
description: Configure and compile the debug build with ASan/UBSan sanitizers
---

# build-debug

Run from the activated local toolchain (direnv loads it via `.envrc`, Nix on
Linux/macOS and MSYS2 UCRT64 on Windows). Use the standard scripts rather than
hand-running `meson setup --reconfigure`:

```sh
Scripts/Linux/BuildMeson.bash       # Linux/Nix, ASan+UBSan available
meson compile -C Build
meson test -C Build
```

On Windows, use `Scripts/Windows/BuildMeson.ps1` from the environment provided
by `Scripts/Windows/Setup.ps1`. It probes sanitizer support and currently falls
back to plain Debug because MSYS2 UCRT64 GCC has no sanitizer runtime. That
fallback is not sanitizer validation: use Linux/Nix for ASan/UBSan and TSan.
On Windows without direnv, prefix the Meson commands with
`.\Scripts\Windows\Setup.ps1 -Command "…"`.

Notes:

- Sanitizers slow execution; use Release for benchmark numbers (see the
  `write-benchmarks` skill).
- Failed tests and benchmarks exit **84**, not 1. Run them through
  `meson test -C Build` or directly under `Build/Source/Meson/Tests/`.
- Reconfigure after adding, removing or renaming a source file with the same
  platform-specific `BuildMeson` script (`rules/build.md`).
