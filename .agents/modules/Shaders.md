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

There is deliberately no `LUMEN_ATTRIB_NORMAL`/`UV` in this header: the forward pipeline declares exactly two
attributes. The vertex normal is read by the raster surface stage only.

The module also owns the path tracing pass GLSL: reusable include libraries
under `Public/Lumen/` (`Camera/`, `Color/` with `Luminance.glsl` and `Display.glsl`, `Core/`, `Geometry/` with
`Octahedral.glsl` normal encoding and the shading point `HitPoint.glsl`, `Lighting/`, `Material/`, `Noise/` with the tileable `GradientNoise.glsl`
(gradient noise, fractal sum, domain-warped variant with a documented zero mean and
deviation), `Random/`, `Sampling/`) and the complete engine-internal stages under
`Private/Lumen/PathTracing/` (`Layout/`, `Scene/`, `Lighting/` (emitter triangles of the traced scene),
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

## Raster programs

`Private/Lumen/Raster/Programs/` holds the stages of the raster technique, each declaring its program or programs with
`#pragma lumen_program <Name>` (the names of `ERenderRasterProgram`; `modules/ShaderCompiler.md`). The frame block
`LumenRasterFrame`, instanced `Frame`, is declared once in `Private/Lumen/Raster/Layout/FrameParams.glsl`. Programs:
the fullscreen vertex stage shared by `CloudNoise`, `SkyIrradiance`, `Sky`, `Display`, `ResolveSamples`, `Taa`, `Fxaa`,
`EmitterLights` and `CloudShadow`, one pixel stage for each, the two stages of `Shadow` (depth only: its pixel stage is empty), and the
surface vertex stage shared by `Surface`, `Refraction` and `Transmission`, one pixel stage for each.
`EmitterLights` declares its own members under the block name `LumenRasterFrame` (the lights, in the 512 bytes).
`Private/Lumen/Raster/Surface/ShadingPoint.glsl` holds the inputs and the shading point of the three surface pixel stages.
`Private/Lumen/Raster/AntiAliasing/` holds what the raster programs share for anti-aliasing: `Velocity.glsl` (the motion written by
`Surface` and `Sky` for TAA) and `RadianceWeight.glsl` (the `1 / ( 1 + luminance )` weight of the MSAA resolve and of
TAA).
`Private/Lumen/Raster/Lighting/SunShadow.glsl` (`SunVisibility`) reads the cascaded shadow maps; only raster has them, so
it stays private, as does `Raster/Lighting/EmitterLights.glsl` (`EmitterLighting`, the sphere lights of the emissive
surfaces). An array size inside the frame block is written as a number, which the reflection requires.
`Display` upscales the scene radiance, ends with `EncodeDisplay` and writes the depth.
What more than one raster program needs is written once: `StoredRadiance` (`Raster/Layout/FrameParams.glsl`) is how a
radiance is written into the HDR target, and `RasterViewDirection` (`Raster/Surface/ShadingPoint.glsl`) the direction from
the shaded point to the camera.
The fullscreen triangle (`Geometry/FullscreenTriangle.glsl`), the target to shaded pixel mapping
(`Camera/ShadedPixel.glsl`, reads `Frame.Resolve`) and the camera ray of a depth (`Camera/Rays.glsl`) are shared with
the path tracer, as are `CosineHemisphereDirection` (`Sampling/Hemisphere.glsl`) and `EvaluateCloudRankInPeriod`
(`Lighting/CloudNoise.glsl`).

## Shading libraries

`Camera/`, `Color/`, `Lighting/` and `Material/` are what a surface and the sky look like, whatever draws them. They
never include a file of `Private/`, never read a storage buffer and never declare a uniform block. The program that
includes them provides what they read:

| Provided by the program | Read by | Holds |
| --- | --- | --- |
| `Frame.Camera` (`FCameraParams`) | `Camera/Footprint.glsl` | position, basis, field of view, aspect ratio |
| `Frame.Resolve` (`FResolveParams`) | `Camera/Footprint.glsl`, `ShadedPixel.glsl` | shaded extent in pixels, render scale, linear exposure |
| `Frame.Sun` (`FSunParams`) | `Lighting/Sun.glsl`, `Clouds.glsl` | direction, irradiance, disc |
| `Frame.Sky` (`FSkyParams`) | `Lighting/Sky.glsl`, `Clouds.glsl` | zenith and horizon radiance, ground scale |
| `Frame.Clouds` (`FCloudParams`) | `Lighting/Clouds.glsl` | altitude and thickness in metres, density, coverage; `ShadowWeight` is read by `CloudShadow` only |
| `uniform sampler2D CloudNoise` | `Lighting/Clouds.glsl` | one period of the cloud noise, filtered and repeating |

A program includes `Lighting/FrameBlocks.glsl` for these types, then declares a std140 block with the instance name
`Frame` and the members it needs, then includes the libraries. The path tracer does it in `Layout/FrameParams.glsl`.
The C++ values come from `Renderer/Lighting/` (`modules/Renderer.md`).

- `Material/Surface.glsl`: `FPackedSurface`, the 48 bytes the CPU writes, `FSurface`, what the lobes read, and
  `UnpackSurface` from one to the other. Where the packed surface comes from belongs to the program.
- `Material/Bsdf.glsl`: `BsdfEvaluate` and `BsdfSample` for an `FHitPoint` and an `FSurface`.
- `Lighting/Sky.glsl`: `SkyRadiance`, with clouds and the sun disc.
- `Color/Display.glsl`: `EncodeDisplay( Radiance, Exposure, Pixel )`, exposure, ACES, sRGB and dither; a radiance
  that is not finite shows black. Every technique
  ends with it, so the same radiance shows as the same colour.

**Single source of truth for shared helpers (do not re-inline them locally):**

- `Core/Math.glsl`: `Square`, `Pow5`, `Saturate` (float/vec3), `MaxComponent` (vec3/uvec3), `TentWeight3x3` (the one
  3x3 tent kernel shared by `Denoise/Wavelet.glsl` and the path tracing `Present.frag` blend), `IsFinite`, `SafeNormalize`,
  `SafeInverse`, `BuildOrthonormalBasis`. Prefer these over hand-written `max( max( r, g ), b )` or `clamp( ..., 0.0, 1.0 )`.
- `Core/Constants.glsl`: pi and its multiples, `LUMEN_GOLDEN_RATIO` and `LUMEN_GOLDEN_ANGLE` (radians). A number that has a
  name here is never written as digits elsewhere.
- `Material/Fresnel.glsl`: `InterfaceIor( bEntering, Ior )` is the only place that turns the index of a surface into the
  relative index of the side the ray comes from. `FresnelDielectric` takes its result.
- `Camera/ShadedPixel.glsl`: `LastShadedPixel()` is the last valid texel of the shaded extent, for every clamp of a read.
- `Storage/SlotLayout.glsl` (path tracing): `LastSlotCell( SlotPixel )` is the same for the cells of one slot.
- `Random/Pcg.glsl`: `HashToUnitFloat` / `HashToUnitFloat2` are the only conversion of 24 high bits to `[0, 1)`
  (`>> 8u` times `2^-24`); `RngNextFloat` uses them too.
- `Color/SharedExponent.glsl`: both pack formats round mantissas through `SharedExponentMantissa` (single retry on
  rounding overflow; the 9-bit retry is required even though `Color` is pre-clamped — never delete it).
- `Integrator/Camera.glsl` `GenerateSamplePrimaryRay`: any PT kernel that traces a pixel's jittered primary ray must
  draw it through this function from `RngCreate( uvec3( Pixel, Frame.Integrator.SampleIndex ) )`, so `Trace`, `Reproject`
  and `Compose` follow the exact same ray and random stream.
- `Lighting/EmissiveLights.glsl` `EmissiveLightPdf` is the single emitter PDF formula used both by `SampleEmissiveLight`
  and by MIS (`DirectLighting.glsl`). `Storage/SurfaceGuide.glsl` owns the guide bit layout (`SurfaceGuideNormalBytes`
  for raw byte comparisons, `SurfaceGuideNormal`/`SurfaceGuideDepth` otherwise).
- Include hygiene: include only the headers whose symbols the file itself names, and never re-include a header already
  pulled in transitively. Interface headers `Layout/FrameParams.glsl` and `Layout/SceneBuffers.glsl` remain the
  exception, included by each stage root exactly once under the include-once-per-stage rule above.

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
- `Tests/Functional/Shaders/SharedLibraryTests.cpp` (`Shaders` suite): scans by directory every subdirectory of the
  packaged `<test-exe>/Lumen/` except `PathTracing` (no hardcoded library list), checking recursively that no file
  references `Lumen/PathTracing/` or `LUMEN_PT_`. Never narrow it back to a fixed list of directory names.
- `ShaderCompiler`'s `ForwardShaderContractTests.cpp` compiles the real header
  and the real example program (virtual-include and search-root paths) and
  pins reflected offsets 0/64/128 and the 192-byte inline block.

## Notes for agents

- No C++ API is exported. If a generated header or a real translation unit is
  ever needed, revisit the `Type` choice instead of growing a token `.cpp`
  purely to justify a shared library.
- Sources are globbed at configure time: reconfigure after adding files
  (the `BuildMeson` scripts, per `rules/build.md`).
