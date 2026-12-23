/**
 * @file Contract.glsl
 * @brief Constants shared with the C++ pass: binding points, slot flags and traversal limits.
 * @details Mirrored by Renderer/PathTracing/PathTracingConstants.hpp. Uniform buffers, storage buffers, texture
 *          units and image units are separate binding spaces, so the same index may appear in several groups.
 *          Stage roots include FrameParams.glsl/SceneBuffers.glsl exactly once before any path tracing
 *          library: libraries must never include those interface headers themselves (the expander is
 *          verbatim and reflection does not evaluate include guards; see Trace.comp).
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

/** Texture units. Every stage draws from this one set and declares only what it reads. */
#define LUMEN_PT_BINDING_LIGHTING_TEXTURE 0
#define LUMEN_PT_BINDING_GUIDE_TEXTURE 1
#define LUMEN_PT_BINDING_ALBEDO_TEXTURE 2
#define LUMEN_PT_BINDING_CLOUD_NOISE_TEXTURE 3

/** Image units, drawn from in the same way. */
#define LUMEN_PT_BINDING_HISTORY_IMAGE 0
#define LUMEN_PT_BINDING_HISTORY_GUIDE_IMAGE 1
#define LUMEN_PT_BINDING_ALBEDO_IMAGE 2
#define LUMEN_PT_BINDING_GUIDE_IMAGE 3
#define LUMEN_PT_BINDING_OUTPUT_IMAGE 4

/**
 * A slot is one pixel of every 2x2 block: a frame traces one slot, four frames trace every pixel once.
 */
#define LUMEN_PT_SLOT_SIDE 2
#define LUMEN_PT_SLOT_COUNT 4

/** Bits of Frame.Slots.Flags. */
#define LUMEN_PT_SLOTS_SETTLED 1u
#define LUMEN_PT_SLOTS_SMOOTH 2u
#define LUMEN_PT_SLOTS_COMPLETE 4u

/** Bits of Frame.History.Flags. */
#define LUMEN_PT_HISTORY_CAMERA_MOVED 1u
#define LUMEN_PT_HISTORY_LIGHTING_CHANGED 2u

/** A child reference of a BVH node: an inner node index, or a leaf (this bit, a triangle count, a first triangle). */
#define LUMEN_PT_BVH_LEAF_BIT 0x80000000u
#define LUMEN_PT_BVH_LEAF_COUNT_SHIFT 24u
#define LUMEN_PT_BVH_LEAF_COUNT_MASK 0x7Fu
#define LUMEN_PT_BVH_LEAF_FIRST_MASK 0xFFFFFFu

/** Deepest BVH the builder may emit; the C++ builder rejects deeper trees by name. */
#define LUMEN_PT_BVH_MAX_DEPTH 32
#define LUMEN_PT_BVH_STACK_SIZE 32u

/** Invocations of every kernel that traces rays: the traversal stacks live in memory shared by the group. */
#define LUMEN_PT_TRACE_GROUP_SIZE 64

/** Hard cap on path length, whatever the frame parameters ask for (a GPU hang is not a valid input). */
#define LUMEN_PT_MAX_BOUNCES_LIMIT 32u

#endif // LUMEN_PT_LAYOUT_CONTRACT_GLSL
