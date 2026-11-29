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
6. If the module must boot at runtime (engine module), derive from `TModule<T>`
   and use `LUMEN_REGISTER_MODULE` in its private source (the macro lives in
   `Source/Launch/Public/Engine/LaunchEngineModule.hpp`). `FModuleManager`
   reconciles the registered descriptors; there is no
   `Source/Launch/Public/Engine/Modules/` directory to edit.
7. Reconfigure: `meson setup Build --reconfigure` on an existing tree (a
   fresh tree is configured without it — `rules/build.md:73-75`). New module
   names must not
   collide with tags: the PR scope will pick up `Source/<Name>` automatically
   (`workflows/git-workflow.md`).
