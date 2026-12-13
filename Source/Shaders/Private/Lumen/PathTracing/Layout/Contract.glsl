/**
 * @file Contract.glsl
 * @brief Constants shared with the C++ pass: binding points and traversal limits.
 * @details Mirrored by Renderer/PathTracing/PathTracingConstants.hpp. Uniform buffers, storage buffers and
 *          texture units are separate binding spaces, so the same index may appear in several groups.
 *          Stage roots include FrameParams.glsl/SceneBuffers.glsl exactly once before any path tracing
 *          library: libraries must never include those interface headers themselves (the expander is
 *          verbatim and reflection does not evaluate include guards; see Accumulate.frag).
 */

#ifndef LUMEN_PT_LAYOUT_CONTRACT_GLSL
#define LUMEN_PT_LAYOUT_CONTRACT_GLSL

/** Uniform buffer binding. */
#define LUMEN_PT_BINDING_FRAME_PARAMS 0

/** Shader storage buffer bindings. */
#define LUMEN_PT_BINDING_NODES 0
#define LUMEN_PT_BINDING_TRIANGLES 1
#define LUMEN_PT_BINDING_NORMALS 2
#define LUMEN_PT_BINDING_NORMAL_INDICES 3
#define LUMEN_PT_BINDING_SURFACES 4
#define LUMEN_PT_BINDING_EMISSIVES 5

/**
 * Texture unit bindings of the trace stage (Accumulate.frag): the previous frame's history (long average,
 * surface, short average). The C++ pass binds them in increasing unit order, colour first.
 */
#define LUMEN_PT_BINDING_HISTORY_COLOR_TEXTURE 0
#define LUMEN_PT_BINDING_HISTORY_GEOMETRY_TEXTURE 1
#define LUMEN_PT_BINDING_HISTORY_FAST_TEXTURE 2

/**
 * Texture unit bindings of the post stage (Resolve.frag): the illumination being filtered, the current
 * geometry and the albedo. Bound in increasing unit order as well.
 */
#define LUMEN_PT_BINDING_FILTER_INPUT_TEXTURE 0
#define LUMEN_PT_BINDING_GEOMETRY_TEXTURE 1
#define LUMEN_PT_BINDING_ALBEDO_TEXTURE 2

/** Colour attachments of the trace stage. */
#define LUMEN_PT_OUTPUT_COLOR 0
#define LUMEN_PT_OUTPUT_GEOMETRY 1
#define LUMEN_PT_OUTPUT_ALBEDO 2
#define LUMEN_PT_OUTPUT_FAST 3

/**
 * Passes of the post stage, selected by Frame.Denoise.Pass. The first wavelet pass reads the temporal
 * accumulation (alpha holds the history length); later ones read the previous pass (alpha holds the
 * variance). The resolve passes write the displayable image.
 */
#define LUMEN_PT_PASS_FIRST_WAVELET 0u
#define LUMEN_PT_PASS_WAVELET 1u
#define LUMEN_PT_PASS_RESOLVE_FILTERED 2u
#define LUMEN_PT_PASS_RESOLVE_ACCUMULATED 3u

/** Bits of Frame.History.Flags. */
#define LUMEN_PT_HISTORY_CAMERA_MOVED 1u
#define LUMEN_PT_HISTORY_LIGHTING_CHANGED 2u

/** Deepest BVH the builder may emit; the C++ builder rejects deeper trees by name. */
#define LUMEN_PT_BVH_MAX_DEPTH 32
#define LUMEN_PT_BVH_STACK_SIZE ( LUMEN_PT_BVH_MAX_DEPTH + 2 )

/** Hard cap on path length, whatever the frame parameters ask for (a GPU hang is not a valid input). */
#define LUMEN_PT_MAX_BOUNCES_LIMIT 32u

#endif // LUMEN_PT_LAYOUT_CONTRACT_GLSL
