/**
 * @file PathTracingConstants.hpp
 * @brief CPU mirror of the path tracing GLSL contract.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Vec.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <cstddef>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @enum EPTSceneBufferSlot
     * @brief Canonical ordering of the six scene storage buffers consumed by the path tracer.
     */
    enum class EPTSceneBufferSlot : USize
    {
        Nodes = 0ULL,
        Triangles,
        Normals,
        NormalIndices,
        Surfaces,
        Emissives,
        Count,
    };

    inline constexpr USize SceneBufferSlotCount         = static_cast<USize>( EPTSceneBufferSlot::Count );
    inline constexpr UInt32 MaxBvhDepth                 = 32U;
    inline constexpr UInt32 MaxBouncesLimit             = 32U;
    inline constexpr Float32 DefaultRayEpsilon          = 1.0e-4F;
    inline constexpr Float32 DefaultMaxRadiance         = 32.0F;
    inline constexpr UInt32 DefaultRussianRouletteDepth = 3U;

    static_assert( SceneBufferSlotCount == static_cast<USize>( FRenderPathTracingShaderSet::ExpectedSceneBufferCount ),
                   "Scene buffer count must match the public shader contract." );
    static_assert( sizeof( Maths::FVec3f ) == 12ULL and alignof( Maths::FVec3f ) == 4ULL,
                   "std140/std430 vec3 packing relies on a 12-byte, 4-aligned vector" );

    /**
     * @struct FPTCameraParams
     * @brief Camera parameters for the path tracer.
     */
    struct FPTCameraParams final
    {
        Maths::FVec3f Position;
        Float32 TanHalfFovY = 0.0F;
        Maths::FVec3f Forward;
        Float32 AspectRatio = 1.0F;
        Maths::FVec3f Right;
        Float32 PaddingRight = 0.0F;
        Maths::FVec3f Up;
        Float32 PaddingUp = 0.0F;
    };

    /**
     * @struct FPTSunParams
     * @brief Sun parameters for the path tracer.
     */
    struct FPTSunParams final
    {
        Maths::FVec3f Direction;
        Float32 CosAngularRadius = 1.0F;
        Maths::FVec3f Irradiance;
        Float32 SolidAngle = 0.0F;
    };

    /**
     * @struct FPTSkyParams
     * @brief Sky parameters for the path tracer.
     */
    struct FPTSkyParams final
    {
        Maths::FVec3f ZenithRadiance;
        Float32 PaddingZenith = 0.0F;
        Maths::FVec3f HorizonRadiance;
        Float32 PaddingHorizon = 0.0F;
        Maths::FVec3f GroundRadiance;
        Float32 PaddingGround = 0.0F;
    };

    /**
     * @struct FPTCloudParams
     * @brief Cloud parameters for the path tracer.
     */
    struct FPTCloudParams final
    {
        Float32 Altitude   = 0.0F;
        Float32 Thickness  = 0.0F;
        Float32 Density    = 0.0F;
        Float32 Coverage   = 0.0F;
        Float32 WindOffset = 0.0F;
        Float32 SeedOffset = 0.0F;
        Float32 PaddingA   = 0.0F;
        Float32 PaddingB   = 0.0F;
    };

    /**
     * @struct FPTIntegratorParams
     * @brief Integrator parameters for the path tracer.
     */
    struct FPTIntegratorParams final
    {
        UInt32 SampleIndex          = 0U;
        UInt32 HistoryCount         = 0U;
        UInt32 MaxBounces           = 1U;
        UInt32 RussianRouletteDepth = DefaultRussianRouletteDepth;
        Float32 RayEpsilon          = DefaultRayEpsilon;
        Float32 MaxRadiance         = DefaultMaxRadiance;
        Float32 PaddingA            = 0.0F;
        Float32 PaddingB            = 0.0F;
    };

    /**
     * @struct FPTSceneCounts
     * @brief Scene counts for the path tracer.
     */
    struct FPTSceneCounts final
    {
        UInt32 NodeCount     = 0U;
        UInt32 TriangleCount = 0U;
        UInt32 SurfaceCount  = 0U;
        UInt32 EmissiveCount = 0U;
    };

    /**
     * @struct FPTResolveParams
     * @brief Resolve parameters for the path tracer.
     */
    struct FPTResolveParams final
    {
        Float32 InternalExtentX = 1.0F;
        Float32 InternalExtentY = 1.0F;
        Float32 RenderScale     = 1.0F;
        Float32 Exposure        = 1.0F;
    };

    /**
     * @struct FPTFrameParams
     * @brief Frame parameters for the path tracer (std140, 240 bytes).
     */
    struct FPTFrameParams final
    {
        FPTCameraParams Camera;
        FPTSunParams Sun;
        FPTSkyParams Sky;
        FPTCloudParams Clouds;
        FPTIntegratorParams Integrator;
        FPTSceneCounts Scene;
        FPTResolveParams Resolve;
    };

    static_assert( offsetof( FPTCameraParams, Position ) == 0ULL );
    static_assert( offsetof( FPTCameraParams, TanHalfFovY ) == 12ULL );
    static_assert( offsetof( FPTCameraParams, Forward ) == 16ULL );
    static_assert( offsetof( FPTCameraParams, AspectRatio ) == 28ULL );
    static_assert( offsetof( FPTCameraParams, Right ) == 32ULL );
    static_assert( offsetof( FPTCameraParams, Up ) == 48ULL );
    static_assert( sizeof( FPTCameraParams ) == 64ULL );

    static_assert( offsetof( FPTSunParams, Direction ) == 0ULL );
    static_assert( offsetof( FPTSunParams, CosAngularRadius ) == 12ULL );
    static_assert( offsetof( FPTSunParams, Irradiance ) == 16ULL );
    static_assert( offsetof( FPTSunParams, SolidAngle ) == 28ULL );
    static_assert( sizeof( FPTSunParams ) == 32ULL );

    static_assert( offsetof( FPTSkyParams, ZenithRadiance ) == 0ULL );
    static_assert( offsetof( FPTSkyParams, HorizonRadiance ) == 16ULL );
    static_assert( offsetof( FPTSkyParams, GroundRadiance ) == 32ULL );
    static_assert( sizeof( FPTSkyParams ) == 48ULL );

    static_assert( offsetof( FPTCloudParams, Altitude ) == 0ULL );
    static_assert( offsetof( FPTCloudParams, Thickness ) == 4ULL );
    static_assert( offsetof( FPTCloudParams, Density ) == 8ULL );
    static_assert( offsetof( FPTCloudParams, Coverage ) == 12ULL );
    static_assert( offsetof( FPTCloudParams, WindOffset ) == 16ULL );
    static_assert( offsetof( FPTCloudParams, SeedOffset ) == 20ULL );
    static_assert( sizeof( FPTCloudParams ) == 32ULL );

    static_assert( offsetof( FPTIntegratorParams, SampleIndex ) == 0ULL );
    static_assert( offsetof( FPTIntegratorParams, HistoryCount ) == 4ULL );
    static_assert( offsetof( FPTIntegratorParams, MaxBounces ) == 8ULL );
    static_assert( offsetof( FPTIntegratorParams, RussianRouletteDepth ) == 12ULL );
    static_assert( offsetof( FPTIntegratorParams, RayEpsilon ) == 16ULL );
    static_assert( offsetof( FPTIntegratorParams, MaxRadiance ) == 20ULL );
    static_assert( sizeof( FPTIntegratorParams ) == 32ULL );

    static_assert( offsetof( FPTSceneCounts, NodeCount ) == 0ULL );
    static_assert( offsetof( FPTSceneCounts, EmissiveCount ) == 12ULL );
    static_assert( sizeof( FPTSceneCounts ) == 16ULL );

    static_assert( offsetof( FPTResolveParams, InternalExtentX ) == 0ULL );
    static_assert( offsetof( FPTResolveParams, RenderScale ) == 8ULL );
    static_assert( offsetof( FPTResolveParams, Exposure ) == 12ULL );
    static_assert( sizeof( FPTResolveParams ) == 16ULL );

    static_assert( offsetof( FPTFrameParams, Camera ) == 0ULL );
    static_assert( offsetof( FPTFrameParams, Sun ) == 64ULL );
    static_assert( offsetof( FPTFrameParams, Sky ) == 96ULL );
    static_assert( offsetof( FPTFrameParams, Clouds ) == 144ULL );
    static_assert( offsetof( FPTFrameParams, Integrator ) == 176ULL );
    static_assert( offsetof( FPTFrameParams, Scene ) == 208ULL );
    static_assert( offsetof( FPTFrameParams, Resolve ) == 224ULL );
    static_assert( sizeof( FPTFrameParams ) == 240ULL );
    static_assert( sizeof( FPTFrameParams ) == FRenderPathTracingShaderSet::ExpectedInlineConstantBytes );

    /**
     * @struct FPTBvhNode
     * @brief BVH node for the path tracer.
     */
    struct FPTBvhNode final
    {
        Maths::FVec3f BoundsMin;
        UInt32 FirstChildOrTriangle = 0U;
        Maths::FVec3f BoundsMax;
        UInt32 TriangleCount = 0U;
    };

    /**
     * @struct FPTPackedTriangle
     * @brief Packed triangle for the path tracer.
     */
    struct FPTPackedTriangle final
    {
        Maths::FVec3f Vertex0;
        UInt32 SurfaceIndex = 0U;
        Maths::FVec3f Vertex1;
        Float32 PaddingVertex1 = 0.0F;
        Maths::FVec3f Vertex2;
        Float32 PaddingVertex2 = 0.0F;
    };

    /**
     * @struct FPTPackedNormal
     * @brief Packed normal for the path tracer.
     */
    struct FPTPackedNormal final
    {
        Maths::FVec3f Normal;
        Float32 Padding = 0.0F;
    };

    /**
     * @struct FPTPackedSurface
     * @brief Packed surface for the path tracer.
     */
    struct FPTPackedSurface final
    {
        Maths::FVec3f BaseColor;
        Float32 Metallic = 0.0F;
        Maths::FVec3f Emission;
        Float32 EmissionStrength = 0.0F;
        Float32 Roughness        = 0.5F;
        Float32 Transmission     = 0.0F;
        Float32 Ior              = 1.5F;
        Float32 Clearcoat        = 0.0F;
    };

    /**
     * @struct FPTPackedEmissive
     * @brief Packed emissive for the path tracer.
     */
    struct FPTPackedEmissive final
    {
        UInt32 TriangleIndex = 0U;
        Float32 Area         = 0.0F;
        Float32 PaddingA     = 0.0F;
        Float32 PaddingB     = 0.0F;
    };

    static_assert( offsetof( FPTBvhNode, BoundsMin ) == 0ULL );
    static_assert( offsetof( FPTBvhNode, FirstChildOrTriangle ) == 12ULL );
    static_assert( offsetof( FPTBvhNode, BoundsMax ) == 16ULL );
    static_assert( offsetof( FPTBvhNode, TriangleCount ) == 28ULL );
    static_assert( sizeof( FPTBvhNode ) == 32ULL );

    static_assert( offsetof( FPTPackedTriangle, Vertex0 ) == 0ULL );
    static_assert( offsetof( FPTPackedTriangle, SurfaceIndex ) == 12ULL );
    static_assert( offsetof( FPTPackedTriangle, Vertex1 ) == 16ULL );
    static_assert( offsetof( FPTPackedTriangle, Vertex2 ) == 32ULL );
    static_assert( sizeof( FPTPackedTriangle ) == 48ULL );

    static_assert( offsetof( FPTPackedNormal, Normal ) == 0ULL );
    static_assert( sizeof( FPTPackedNormal ) == 16ULL );

    static_assert( offsetof( FPTPackedSurface, BaseColor ) == 0ULL );
    static_assert( offsetof( FPTPackedSurface, Metallic ) == 12ULL );
    static_assert( offsetof( FPTPackedSurface, Emission ) == 16ULL );
    static_assert( offsetof( FPTPackedSurface, EmissionStrength ) == 28ULL );
    static_assert( offsetof( FPTPackedSurface, Roughness ) == 32ULL );
    static_assert( offsetof( FPTPackedSurface, Transmission ) == 36ULL );
    static_assert( offsetof( FPTPackedSurface, Ior ) == 40ULL );
    static_assert( offsetof( FPTPackedSurface, Clearcoat ) == 44ULL );
    static_assert( sizeof( FPTPackedSurface ) == 48ULL );

    static_assert( offsetof( FPTPackedEmissive, TriangleIndex ) == 0ULL );
    static_assert( offsetof( FPTPackedEmissive, Area ) == 4ULL );
    static_assert( sizeof( FPTPackedEmissive ) == 16ULL );

} // namespace PathTracing

} // namespace Lumen
