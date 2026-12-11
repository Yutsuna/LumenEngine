/**
 * @file SceneBuffers.glsl
 * @brief Scene storage buffers (std430) and their bounds-aware accessors.
 * @details The only file that declares scene resources. Algorithms read them through the Load* accessors,
 *          so robustness lives in one place: define LUMEN_PT_VALIDATE_ACCESS (debug and validation builds)
 *          to clamp every index to the size of the buffer that is actually bound.
 *          Structs mirror the FPacked* types of Renderer/PathTracing/PathTracingConstants.hpp byte for byte.
 */

#ifndef LUMEN_PT_LAYOUT_SCENE_BUFFERS_GLSL
#define LUMEN_PT_LAYOUT_SCENE_BUFFERS_GLSL

#include <Lumen/PathTracing/Layout/Contract.glsl>

/** BVH node, 32 bytes. Leaf when TriangleCount > 0, otherwise the right child is FirstChildOrTriangle + 1. */
struct FBvhNode
{
    vec3 BoundsMin;
    uint FirstChildOrTriangle;
    vec3 BoundsMax;
    uint TriangleCount;
};

/** World-space triangle, 48 bytes. Winding is counter-clockwise seen from the outside. */
struct FPackedTriangle
{
    vec3  Vertex0;
    uint  SurfaceIndex;
    vec3  Vertex1;
    float PaddingVertex1;
    vec3  Vertex2;
    float PaddingVertex2;
};

/** World-space smooth normal, 16 bytes. */
struct FPackedNormal
{
    vec3  Normal;
    float Padding;
};

/** Principled surface, 48 bytes. */
struct FPackedSurface
{
    vec3  BaseColor;
    float Metallic;
    vec3  Emission;
    float EmissionStrength;
    float Roughness;
    float Transmission;
    float Ior;
    float Clearcoat;
};

/** One emissive triangle, 16 bytes. */
struct FPackedEmissive
{
    uint  TriangleIndex;
    float Area;
    float PaddingA;
    float PaddingB;
};

layout( std430, binding = LUMEN_PT_BINDING_NODES ) readonly buffer LumenPathTracingNodes
{
    FBvhNode SceneNodes[];
};

layout( std430, binding = LUMEN_PT_BINDING_TRIANGLES ) readonly buffer LumenPathTracingTriangles
{
    FPackedTriangle SceneTriangles[];
};

layout( std430, binding = LUMEN_PT_BINDING_NORMALS ) readonly buffer LumenPathTracingNormals
{
    FPackedNormal SceneNormals[];
};

/** Three entries per triangle, in the order of the triangle buffer: indices into SceneNormals. */
layout( std430, binding = LUMEN_PT_BINDING_NORMAL_INDICES ) readonly buffer LumenPathTracingNormalIndices
{
    uint SceneNormalIndices[];
};

layout( std430, binding = LUMEN_PT_BINDING_SURFACES ) readonly buffer LumenPathTracingSurfaces
{
    FPackedSurface SceneSurfaces[];
};

layout( std430, binding = LUMEN_PT_BINDING_EMISSIVES ) readonly buffer LumenPathTracingEmissives
{
    FPackedEmissive SceneEmissives[];
};

/* */

#ifdef LUMEN_PT_VALIDATE_ACCESS
    #define LUMEN_PT_INDEX( InBuffer, InIndex ) min( ( InIndex ), uint( InBuffer.length() ) - 1u )
#else
    #define LUMEN_PT_INDEX( InBuffer, InIndex ) ( InIndex )
#endif

FBvhNode LoadBvhNode ( const uint InIndex )
{
    return SceneNodes[ LUMEN_PT_INDEX( SceneNodes, InIndex ) ];
}

FPackedTriangle LoadTriangle ( const uint InIndex )
{
    return SceneTriangles[ LUMEN_PT_INDEX( SceneTriangles, InIndex ) ];
}

FPackedNormal LoadNormal ( const uint InIndex )
{
    return SceneNormals[ LUMEN_PT_INDEX( SceneNormals, InIndex ) ];
}

uint LoadNormalIndex ( const uint InIndex )
{
    return SceneNormalIndices[ LUMEN_PT_INDEX( SceneNormalIndices, InIndex ) ];
}

FPackedSurface LoadPackedSurface ( const uint InIndex )
{
    return SceneSurfaces[ LUMEN_PT_INDEX( SceneSurfaces, InIndex ) ];
}

FPackedEmissive LoadEmissive ( const uint InIndex )
{
    return SceneEmissives[ LUMEN_PT_INDEX( SceneEmissives, InIndex ) ];
}

#endif // LUMEN_PT_LAYOUT_SCENE_BUFFERS_GLSL
