# Module: Shaders

- **Type:** static library (`Source/Shaders/meson.build`), depends on `Core`.
  Resources-only: no C++ sources, no `Private/` directory. The build produces
  an empty archive; the module exists to own one shader header and to ship it
  beside consumers through `ResourceFiles`.
- **Status:** built. Listed after `ShaderCompiler` in `ModuleNames`
  (`Source/meson.build`).

## Role

Owns the engine's forward-pass GLSL contract as a single include-only header,
`Public/Lumen/Forward.glsl`, included by root shaders after `#version 460 core`:

- `LUMEN_ATTRIB_POSITION 0` / `LUMEN_ATTRIB_COLOR 1` — the fixed locations the
  renderer's forward pass declares (`RenderForwardPass.cpp`).
- One std140 block `LumenForward` (instance `Frame`, binding 0) holding `View`,
  `Projection`, `World` at byte offsets 0/64/128 — the 192 inline-constant
  bytes the forward pass writes (`FForwardInlineConstants` in Renderer is the
  C++ source of this layout). `ValidateForwardShaderProgram` in ShaderCompiler
  enforces the name, instance, binding and member offsets at load/build time.

There is deliberately no `LUMEN_ATTRIB_NORMAL`/`UV` yet: the forward pipeline
declares exactly two attributes and `FRenderGeometryVertex` carries only
position and color, so extra defines would promise an unsupported layout.

## Boundary contract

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
    provider does this from the executable directory; the `TriangleGame`
    example's manual adapter does the same until it migrates), or
  - add `Source/Shaders/Public` to the loader search roots (in-repo tools and
    tests, whose working directory is the project root); the build-time
    `ShadersTests` instead receives the header path explicitly.
  A missing header fails the load with a located `IncludeNotFound` diagnostic;
  it never falls back to silent constants.
- Scope limit: the split per-frame/per-object UBOs of the `TEMP/` proposal
  (`Frame@binding 0` + `Object@binding 1`) are **not** supported — the forward
  pass feeds a single inline-constant block, and the Renderer binding-type
  surface is sampler-only today. Supporting them is a Renderer/RHI feature,
  tracked separately; do not encode it in this header.

## Tests and benchmarks

- `Tests/Functional/Shaders/ForwardGlslTests.cpp` (`ShadersTests` suite):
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
