# Module: ShadersTests

- **Type:** executable (`Source/ShadersTests/meson.build`), depends on
  `Core` and `ShaderCompiler`. No tests or benchmarks of its own.
- **Status:** built. Listed after `ShaderCompiler` in `ModuleNames`
  (`Source/meson.build`) so the Meson passes can cook `ShaderFiles` programs
  of later modules.

## Role

Build-time validator binary (`ShadersTests`, `Private/Main.cpp`): compiles
one vertex/pixel pair through `FShaderCompiler` with the real
`Lumen/Forward.glsl` registered as the `Lumen/Forward.glsl` virtual include,
applies `ValidateForwardShaderProgram`, writes its stamp file and exits
non-zero (84) with located diagnostics on the first failure. The Meson
`Private` pass invokes it through one `custom_target` per `ShaderFiles`
program, so a broken forward interface fails the build instead of the launch.
Driver compilation stays authoritative at session-open time.

It also cooks the engine raster shader set: with `--RasterRoot=<packaged tree> --StampPath=<stamp>` it loads the set
as a session does (`LoadRasterShaderSet`), so a broken raster program fails the build. The `EngineRasterShaders_cook`
target (`Source/Meson/Private/meson.build`) runs it on the packaged copies, with every packaged shader as input.

## Boundary contract

- CLI, forward mode: `--ForwardPath=<path> --ProgramName=<program> --VertexPath=<vert> --PixelPath=<frag> --StampPath=<stamp>`
  (all five required, bound through `Parser::FromCommandLine` like `Launch`;
  keys are case-insensitive, unknown flags fail, and `--help`/`-h` prints the
  reflection-generated schema). The header path is explicit (no
  executable-directory or cwd assumption), so the tool behaves identically
  from any working directory.
- Wiring keys: modules declare `ShaderFiles` (paired `.vert`/`.frag` files);
  the pass validates pairs/duplicates/extensions at configure time, stages
  module-scoped copies (`<Module>.resources/<file>`, suffix from
  `ModuleResourceDirSuffix` in `Source/Meson/meson.build` so the directory never
  collides with a `<Module>` executable) beside the module target, cooks
  every program, and generates the module's manifest translation unit
  (`Scripts/Meson/GenerateShaderManifest.py`) whose registrar feeds the
  Runtime bootstrap registry. `ResourceFiles` stays the flat loose-file
  contract; listing one file in both keys is a configure error.
- Known limitation: cooking reruns on program-source and `Forward.glsl`
  changes only. Editing a transitive helper `#include` does not refresh the
  stamp; keep program includes to the engine header (or accept a manual
  rebuild) until include tracking exists.
- No public headers and no exported API: consumers are Meson targets only.
