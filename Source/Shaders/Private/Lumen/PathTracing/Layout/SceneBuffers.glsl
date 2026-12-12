/**
 * @file SceneBuffers.glsl
 * @brief Scene storage buffers (std430) and their bounds-aware accessors.
 */

#ifndef LUMEN_PT_LAYOUT_SCENE_BUFFERS_GLSL
#define LUMEN_PT_LAYOUT_SCENE_BUFFERS_GLSL

#include <Lumen/PathTracing/Layout/Contract.glsl>

/**
 * @struct FBvhNode
 * @brief BVH node, 32 bytes. Leaf when TriangleCount > 0, otherwise the right child is FirstChildOrTriangle + 1.
 */
struct FBvhNode
{
    vec3 BoundsMin;
    uint FirstChildOrTriangle;
    vec3 BoundsMax;
    uint TriangleCount;
};

/**
 * @struct FPackedTriangle
 * @brief World-space triangle, 48 bytes. Winding is counter-clockwise seen from the outside.
 */
struct FPackedTriangle
{
    vec3 Vertex0;
    uint SurfaceIndex;
    vec3 Vertex1;
    float PaddingVertex1;
    vec3 Vertex2;
    float PaddingVertex2;
};

/**
 * @struct FPackedNormal
 * @brief World-space smooth normal, 16 bytes.
 */
struct FPackedNormal
{
    vec3 Normal;
    float Padding;
};

/**
 * @struct FPackedSurface
 * @brief Principled surface, 48 bytes.
 */
struct FPackedSurface
{
    vec3 BaseColor;
    float Metallic;
    vec3 Emission;
    float EmissionStrength;
    float Roughness;
    float Transmission;
    float Ior;
    float Clearcoat;
};

/**
 * @struct FPackedEmissive
 * @brief One emissive triangle and its share of the emitted power, 16 bytes.
 * @details Probability is the chance of sampling this triangle (area times emitted luminance over the scene
 *          total), Cdf the running sum of Probability up to and including this entry (the last one is 1).
 */
struct FPackedEmissive
{
    uint TriangleIndex;
    float Area;
    float Cdf;
    float Probability;
};

/**
 * @layout( std430, binding = LUMEN_PT_BINDING_NODES )
 * @brief BVH nodes for the scene.
 */
layout( std430, binding = LUMEN_PT_BINDING_NODES ) readonly buffer LumenPathTracingNodes
{
    FBvhNode SceneNodes[];
};

/**
 * @layout( std430, binding = LUMEN_PT_BINDING_TRIANGLES )
 * @brief Packed triangle data for the scene.
 */
layout( std430, binding = LUMEN_PT_BINDING_TRIANGLES ) readonly buffer LumenPathTracingTriangles
{
    FPackedTriangle SceneTriangles[];
};

/**
 * @layout( std430, binding = LUMEN_PT_BINDING_NORMALS )
 * @brief Packed normal data for the scene.
 */
layout( std430, binding = LUMEN_PT_BINDING_NORMALS ) readonly buffer LumenPathTracingNormals
{
    FPackedNormal SceneNormals[];
};

/**
 * @layout( std430, binding = LUMEN_PT_BINDING_NORMAL_INDICES )
 * @brief Three entries per triangle, in the order of the triangle buffer: indices into SceneNormals.
 */
layout( std430, binding = LUMEN_PT_BINDING_NORMAL_INDICES ) readonly buffer LumenPathTracingNormalIndices
{
    uint SceneNormalIndices[];
};

/**
 * @layout( std430, binding = LUMEN_PT_BINDING_SURFACES )
 * @brief Packed surface data for the scene.
 */
layout( std430, binding = LUMEN_PT_BINDING_SURFACES ) readonly buffer LumenPathTracingSurfaces
{
    FPackedSurface SceneSurfaces[];
};

/**
 * @layout( std430, binding = LUMEN_PT_BINDING_EMISSIVES )
 * @brief Packed emissive data for the scene.
 */
layout( std430, binding = LUMEN_PT_BINDING_EMISSIVES ) readonly buffer LumenPathTracingEmissives
{
    FPackedEmissive SceneEmissives[];
};

#ifdef LUMEN_PT_VALIDATE_ACCESS
    #define LUMEN_PT_INDEX( InBuffer, InIndex ) min( ( InIndex ), uint( InBuffer.length() ) - 1u )
#else
    #define LUMEN_PT_INDEX( InBuffer, InIndex ) ( InIndex )
#endif

/**
 * @brief Loads a BVH node from the scene buffer.
 */
FBvhNode LoadBvhNode ( const uint InIndex )
{
    return SceneNodes[LUMEN_PT_INDEX( SceneNodes, InIndex )];
}

/**
 * @brief Loads a packed triangle from the scene buffer.
 */
FPackedTriangle LoadTriangle ( const uint InIndex )
{
    return SceneTriangles[LUMEN_PT_INDEX( SceneTriangles, InIndex )];
}

/**
 * @brief Loads a packed normal from the scene buffer.
 */
FPackedNormal LoadNormal ( const uint InIndex )
{
    return SceneNormals[LUMEN_PT_INDEX( SceneNormals, InIndex )];
}

/**
 * @brief Loads a normal index from the scene buffer.
 */
uint LoadNormalIndex ( const uint InIndex )
{
    return SceneNormalIndices[LUMEN_PT_INDEX( SceneNormalIndices, InIndex )];
}

/**
 * @brief Loads a packed surface from the scene buffer.
 */
FPackedSurface LoadPackedSurface ( const uint InIndex )
{
    return SceneSurfaces[LUMEN_PT_INDEX( SceneSurfaces, InIndex )];
}

/**
 * @brief Loads a packed emissive from the scene buffer.
 */
FPackedEmissive LoadEmissive ( const uint InIndex )
{
    return SceneEmissives[LUMEN_PT_INDEX( SceneEmissives, InIndex )];
}

#endif // LUMEN_PT_LAYOUT_SCENE_BUFFERS_GLSL
