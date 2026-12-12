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

/** Texture unit bindings (one per program, so they may share a unit). */
#define LUMEN_PT_BINDING_HISTORY_TEXTURE 0
#define LUMEN_PT_BINDING_ACCUMULATION_TEXTURE 0

/** Deepest BVH the builder may emit; the C++ builder rejects deeper trees by name. */
#define LUMEN_PT_BVH_MAX_DEPTH 32
#define LUMEN_PT_BVH_STACK_SIZE ( LUMEN_PT_BVH_MAX_DEPTH + 2 )

/** Hard cap on path length, whatever the frame parameters ask for (a GPU hang is not a valid input). */
#define LUMEN_PT_MAX_BOUNCES_LIMIT 32u

#endif // LUMEN_PT_LAYOUT_CONTRACT_GLSL
