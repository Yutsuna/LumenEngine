# Module: Shaders

- **Type:** static library (`Source/Shaders/meson.build`), depends on `Core`.
  Resources-only: no C++ sources. The build produces an empty archive; the
  module exists to own every GLSL shader of the engine and to ship them beside
  consumers through structured copies discovered automatically from `Public/`
  under `Lumen/`) resolved via loader search roots. `Private/` holds
  engine-internal stages (the path tracing programs) that only engine code
  loads; `Public/` holds the include libraries any shader may include.
- **Status:** built. Listed after `ShaderCompiler` in `ModuleNames`
  (`Source/meson.build`).

## Role

**Hard rule — single shader owner:** this module is the *only* module allowed
to define GLSL. Every shader (include library, header contract or complete
stage) lives here as a `.glsl` file. Other modules may load and include these
shaders when they need them (path tracing pass in Renderer, client programs
through the Runtime Shader provider, …), but they must **never embed GLSL
inline** — no shader text as C++ string literals, no code-assembled shader
sources, and no build-time embedding of these files into a consumer's binary.
Embedded/inline GLSL is an architectural defect: it duplicates shader
ownership outside this module, hides the code from shader tooling and tests,
and makes the shaders unreadable inside C++ translation units. Consumers load
the files owned here through the mechanisms below (packaged resources
registered as virtual includes, or loader search roots); if a consumer cannot
reach a shader that way, the missing delivery path is fixed here or in the
loader contract — it is never worked around by inlining.

Owns the engine's forward-pass GLSL contract as a single include-only header,
`Public/Lumen/Forward.glsl`, included by root shaders after `#version 460 core`:

- `LUMEN_ATTRIB_POSITION 0` / `LUMEN_ATTRIB_COLOR 1`: the fixed locations the
  renderer's forward pass declares (`RenderForwardPass.cpp`).
- One std140 block `LumenForward` (instance `Frame`, binding 0) holding `View`,
  `Projection`, `World` at byte offsets 0/64/128: the 192 inline-constant
  bytes the forward pass writes (`FForwardInlineConstants` in Renderer is the
  C++ source of this layout). `ValidateForwardShaderProgram` in ShaderCompiler
  enforces the name, instance, binding and member offsets at load/build time.
  `Projection` already has the depth of the device, 1 on the near plane and 0 on the
  far plane: apply it as is (`Projection * View * World`).

There is deliberately no `LUMEN_ATTRIB_NORMAL`/`UV` yet: the forward pipeline
declares exactly two attributes and `FRenderGeometryVertex` carries only
position and color, so extra defines would promise an unsupported layout.

The module also owns the path tracing pass GLSL: reusable include libraries
under `Public/Lumen/` (`Color/` with `Luminance.glsl`, `Core/`, `Geometry/` with
`Octahedral.glsl` normal encoding, `Noise/` with the tileable `GradientNoise.glsl`
(gradient noise, fractal sum, domain-warped variant with a documented zero mean and
deviation), `Random/`, `Sampling/`) and the complete engine-internal stages under
`Private/Lumen/PathTracing/` (`Layout/`, `Scene/`, `Material/`, `Lighting/`,
`Integrator/`, `Storage/` (what each texture holds and where a pixel lives in it), `Denoise/`, `Programs/`,
including their `#include <Lumen/...>` closure). `Programs/` holds the fullscreen vertex stage, the present pixel stage
and one compute stage per kernel, which declares what it is with `#pragma lumen_kernel <Name>` (the names of
`EPathTracingKernel`; what each does is in `modules/Renderer.md`). Binding numbers live
in `Layout/Contract.glsl`. Unlike `Forward.glsl` the PT
roots are complete programs, and the delivery rule is the same: consumers compile
the files owned here through ShaderCompiler's loader (`LoadPathTracingShaderSet`
scans `Programs/` and classifies stages by compiled stage and declared kernel —
zero shader filenames in consumer C++), never embedding their contents in C++. The
include-once-per-stage contract applies verbatim here: each stage root includes
the interface layout headers (`Layout/FrameParams.glsl`, `Layout/SceneBuffers.glsl`)
exactly once, before any PT library, and the libraries must never include those
headers themselves — the expander emits inclusions verbatim and reflection does
not evaluate include guards (the driver does, which covers function-level
deduplication). The std430/std140 offsets in the
`.glsl` contracts mirror the `FPacked*`/`FFrameParams` structs of
`Renderer/PathTracing/PathTracingConstants.hpp`.

## Overlay program

`Private/Lumen/Overlay/` holds the 2D overlay program of the `UI` plugin: `Layout/Frame.glsl` (attribute
locations, atlas binding 0, the std140 `LumenOverlay` block: `Scale`, `Offset`) included by both stages of
`Programs/` (`Overlay.vert`, `Overlay.frag`). It is `Private/`: packaged beside every binary, loaded by
directory scan from `modules/UI.md`; no C++ names a file of it.

## Boundary contract

- **No embedded GLSL anywhere else (hard rule, see Role):** no other module
  may contain shader source inline (string literals, assembled fragments, or
  a build-time embedding step that copies these files into a consumer binary
  as C++ constants). A consumer that needs a shader loads the file owned here.
- The header carries **no `#version`** (the expander keeps only the root
  shader's, with a warning for any other) and uses an `#ifndef` guard, because
  `#pragma once` is not honored by the expander/driver path. Include it **once
  per stage**: the expander emits every inclusion verbatim and reflection does
  not evaluate guards, so a second inclusion currently fails reflection with a
  duplicate-member error (pinned by `ForwardShaderContractTests.cpp`).
- Packaging is structured and **automatic by directory** — no module declares
  shader files: `Source/meson.build` discovers `Public/**/*.glsl` (exported:
  copies preserving the `Public/`-relative path beside every target, executable
  and test binary) and `Private/**/*.glsl` (self: beside the owning module's
  targets/tests only, under `<Game>.resources/` for a game). `Public/Lumen/Forward.glsl` lands as
  `<dir>/Lumen/Forward.glsl`. There is no flat basename copy and no filename
  assumed by consumer code; collisions are configure errors.
- Runtime resolution is the consumer's job, in one of two forms:
  - put a root holding the packaged `Lumen/` tree on the loader search roots —
    the Runtime Shader provider defaults to the executable directory, then to the resources of the game, and knows
    no individual shader file, so includes resolve by filesystem through the
    roots (direct loader consumers/tests may instead register virtual includes
    through the compiler environment), or
  - add `Source/Shaders/Public` to the loader search roots (in-repo tools and
    tests, whose working directory is the project root); the build-time
    `ShadersTests` cook instead receives this module's exported
    `Lumen/Forward.glsl` path derived from its declared `Public/` directory.
  A missing header fails at load with a located diagnostic (`IncludeNotFound`);
  it never falls back to silent constants.
- Scope limit: the forward pass feeds one inline-constant block containing both
  per-frame and per-object matrices. Split per-frame/per-object UBOs would require
  a distinct Renderer/RHI feature; do not encode them in this header.

## Tests and benchmarks

- `Tests/Functional/Shaders/ForwardGlslTests.cpp` (`Shaders` suite):
  reads the packaged `Forward.glsl` beside the test binary and pins define and
  member order plus the no-`#version` rule.
- `ShaderCompiler`'s `ForwardShaderContractTests.cpp` compiles the real header
  and the real example program (virtual-include and search-root paths) and
  pins reflected offsets 0/64/128 and the 192-byte inline block.

## Notes for agents

- No C++ API is exported. If a generated header or a real translation unit is
  ever needed, revisit the `Type` choice instead of growing a token `.cpp`
  purely to justify a shared library.
- Sources are globbed at configure time: reconfigure after adding files
  (the `BuildMeson` scripts, per `rules/build.md`).
