# Module: Shaders

- **Type:** static library (`Source/Shaders/meson.build`), depends on `Core`.
  Resources-only: no C++ sources. The build produces an empty archive; the
  module exists to own every GLSL shader of the engine and to ship them beside
  consumers through `ResourceFiles` / loader search roots. `Private/` holds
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

There is deliberately no `LUMEN_ATTRIB_NORMAL`/`UV` yet: the forward pipeline
declares exactly two attributes and `FRenderGeometryVertex` carries only
position and color, so extra defines would promise an unsupported layout.

The module also owns the path tracing pass GLSL: reusable include libraries
under `Public/Lumen/` (`Color/`, `Core/`, `Geometry/`, `Noise/`, `Random/`,
`Sampling/`) and the complete engine-internal stages under
`Private/Lumen/PathTracing/` (`Layout/`, `Scene/`, `Material/`, `Lighting/`,
`Integrator/`, `Programs/` — `Fullscreen`, `Accumulate` and `Resolve` roots
including their `#include <Lumen/...>` closure). Unlike `Forward.glsl` the PT
roots are complete programs, but the delivery rule is the same: the Renderer
path tracing pass loads the files owned here (packaged resources or loader
search roots covering `Public/` and `Private/`) and compiles the expanded
text; it never embeds their contents in C++. The std430/std140 offsets in the
`.glsl` contracts mirror the `FPacked*`/`FFrameParams` structs of
`Renderer/PathTracing/PathTracingConstants.hpp`.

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
- Packaging is flat: `ResourceFiles` copies the header beside module targets
  as plain `Forward.glsl` (no `Lumen/` directory). Meson therefore provides
  build ordering and the `Public/` include root, **not** runtime resolution.
- Runtime resolution is the consumer's job, in one of two forms:
  - register the packaged `Forward.glsl` text as the virtual include
    `Lumen/Forward.glsl` in the loader environment (the Runtime Shader
    provider does this from the executable directory), or
  - add `Source/Shaders/Public` to the loader search roots (in-repo tools and
    tests, whose working directory is the project root); the build-time
    `ShadersTests` instead receives the header path explicitly.
  A missing header fails the load with a located `IncludeNotFound` diagnostic;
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
