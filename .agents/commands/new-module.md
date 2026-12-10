---
description: Scaffold a new Source module, wire it into the build, and prepare its test/benchmark layout
---

# new-module

1. Scaffold the skeleton:

   ```sh
   python3 Scripts/Tools/NewModule.py <Name>       # creates Source/<Name>/{Public,Private}/ + meson.build
   ```

2. **Register it in the build** — `Scripts/Tools/NewModule.py` does not do this:
   add the name to `ModuleNames` in `Source/meson.build`, **in dependency
   order** (a module can only depend on modules earlier in the list — see
   `skills/meson-build-customization.md` §3). Being listed here compiles the
   module; it does not boot it.
3. Fill the generated `ModuleDefinition` in `Source/<Name>/meson.build`:
   set `Type` (`SharedLibrary` in the generated scaffold; the generic machinery
   falls back to `StaticLibrary`) and `Depends`; add `'ExternalDeps'` for
   pkg-config libraries (see `Source/AppCore/meson.build` SDL3 example). The
   full key table and the target each `Type` produces are in
   `skills/meson-build-customization.md`.
4. Create `Tests/` (auto-discovered) and/or `Benchmarks/` once there is code;
   suites register themselves via `LUMEN_TEST` / `LUMEN_BENCHMARK`
   (`rules/testing.md`).
5. If the module is a shared library: mark public classes with
   `<NAME>_EXPORT` (upper-cased module name) and include the generated
   `<Name>Export.hpp` in public headers (`Scripts/Meson/ExportTemplate.hpp.inl`).
6. Being listed in `ModuleNames` compiles the module; it does not boot it.
   There is no module-registration macro or manager. Boot is Runtime's job:
   `Runtime::FEngineRuntime` is the composition root — it creates its private
   providers (`Source/Runtime/Private/Engine/Modules/`, `FEngineModule`
   subclasses), starts them, delegates to the frame loop and stops them in
   reverse order (`modules/Runtime.md`). Launch parses `Runtime::FEngineConfig`
   and transfers it to `Runtime::Run` together with the game bootstrap hook
   registered via `Launch::RegisterGameBootstrap` (empty by default;
   `modules/Launch.md`). So if the new module must run at engine boot,
   consume it from a Runtime provider (add the provider there, wired to the
   `FEngineBus` topics/requests) and list the module in that consumer's `Depends`/
   `PrivateDepends` (step 3) — do not invent a registration layer in Launch.
7. Reconfigure via `Scripts/Windows/BuildMeson.ps1` on Windows or
   `Scripts/Linux/BuildMeson.bash` in the Nix devshell; both handle existing and
   fresh trees (`rules/build.md:76-87`). New module names must not collide with
   tags: the PR scope will pick up `Source/<Name>` automatically
   (`workflows/git-workflow.md`).
