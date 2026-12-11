/**
 * @file PathTracingConstants.hpp
 * @brief CPU mirror of the path tracing GLSL contract.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Vec.hpp>

#include <cstddef>

namespace Lumen
{

namespace PathTracing
{

    /**
     * Binding points
     */

    inline constexpr UInt32 BindingFrameParams       = 0U;
    inline constexpr UInt32 BindingNodes             = 0U;
    inline constexpr UInt32 BindingTriangles         = 1U;
    inline constexpr UInt32 BindingNormals           = 2U;
    inline constexpr UInt32 BindingNormalIndices     = 3U;
    inline constexpr UInt32 BindingSurfaces          = 4U;
    inline constexpr UInt32 BindingEmissives         = 5U;
    inline constexpr UInt32 BindingHistoryTexture    = 0U;
    inline constexpr UInt32 BindingAccumulationTexture = 0U;

    inline constexpr UInt32 MaxBvhDepth        = 32U;
    inline constexpr UInt32 MaxBouncesLimit    = 32U;

    static_assert( sizeof( Maths::FVec3f ) == 12ULL and alignof( Maths::FVec3f ) == 4ULL,
                   "std140/std430 vec3 packing relies on a 12-byte, 4-aligned vector" );

    /**
     * Frame parameters (std140, one uniform block)
     */

    struct FCameraParams final
    {
        Maths::FVec3f Position;
        Float32       TanHalfFovY = 0.0F;
        Maths::FVec3f Forward;
        Float32       AspectRatio = 1.0F;
        Maths::FVec3f Right;
        Float32       PaddingRight = 0.0F;
        Maths::FVec3f Up;
        Float32       PaddingUp = 0.0F;
    };

    struct FSunParams final
    {
        Maths::FVec3f Direction;
        Float32       CosAngularRadius = 1.0F;
        Maths::FVec3f Irradiance;
        Float32       SolidAngle = 0.0F; /**< 2 pi ( 1 - CosAngularRadius ), computed in double precision. */
    };

    struct FSkyParams final
    {
        Maths::FVec3f ZenithRadiance;
        Float32       PaddingZenith = 0.0F;
        Maths::FVec3f HorizonRadiance;
        Float32       PaddingHorizon = 0.0F;
        Maths::FVec3f GroundRadiance;
        Float32       PaddingGround = 0.0F;
    };

    struct FCloudParams final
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

    struct FIntegratorParams final
    {
        UInt32  SampleIndex          = 0U;
        UInt32  HistoryCount         = 0U;
        UInt32  MaxBounces           = 1U;
        UInt32  RussianRouletteDepth = 3U;
        Float32 RayEpsilon           = 1.0e-4F;
        Float32 MaxRadiance          = 32.0F;
        Float32 PaddingA             = 0.0F;
        Float32 PaddingB             = 0.0F;
    };

    struct FSceneCounts final
    {
        UInt32 NodeCount      = 0U;
        UInt32 TriangleCount  = 0U;
        UInt32 SurfaceCount   = 0U;
        UInt32 EmissiveCount  = 0U;
    };

    struct FResolveParams final
    {
        Float32 InternalExtentX = 1.0F;
        Float32 InternalExtentY = 1.0F;
        Float32 RenderScale     = 1.0F;
        Float32 Exposure        = 1.0F;
    };

    struct FFrameParams final
    {
        FCameraParams     Camera;
        FSunParams        Sun;
        FSkyParams        Sky;
        FCloudParams      Clouds;
        FIntegratorParams Integrator;
        FSceneCounts      Scene;
        FResolveParams    Resolve;
    };

    static_assert( offsetof( FCameraParams, Position ) == 0ULL );
    static_assert( offsetof( FCameraParams, TanHalfFovY ) == 12ULL );
    static_assert( offsetof( FCameraParams, Forward ) == 16ULL );
    static_assert( offsetof( FCameraParams, AspectRatio ) == 28ULL );
    static_assert( offsetof( FCameraParams, Right ) == 32ULL );
    static_assert( offsetof( FCameraParams, Up ) == 48ULL );
    static_assert( sizeof( FCameraParams ) == 64ULL );

    static_assert( offsetof( FSunParams, Direction ) == 0ULL );
    static_assert( offsetof( FSunParams, CosAngularRadius ) == 12ULL );
    static_assert( offsetof( FSunParams, Irradiance ) == 16ULL );
    static_assert( offsetof( FSunParams, SolidAngle ) == 28ULL );
    static_assert( sizeof( FSunParams ) == 32ULL );

    static_assert( offsetof( FSkyParams, ZenithRadiance ) == 0ULL );
    static_assert( offsetof( FSkyParams, HorizonRadiance ) == 16ULL );
    static_assert( offsetof( FSkyParams, GroundRadiance ) == 32ULL );
    static_assert( sizeof( FSkyParams ) == 48ULL );

    static_assert( offsetof( FCloudParams, Altitude ) == 0ULL );
    static_assert( offsetof( FCloudParams, Thickness ) == 4ULL );
    static_assert( offsetof( FCloudParams, Density ) == 8ULL );
    static_assert( offsetof( FCloudParams, Coverage ) == 12ULL );
    static_assert( offsetof( FCloudParams, WindOffset ) == 16ULL );
    static_assert( offsetof( FCloudParams, SeedOffset ) == 20ULL );
    static_assert( sizeof( FCloudParams ) == 32ULL );

    static_assert( offsetof( FIntegratorParams, SampleIndex ) == 0ULL );
    static_assert( offsetof( FIntegratorParams, HistoryCount ) == 4ULL );
    static_assert( offsetof( FIntegratorParams, MaxBounces ) == 8ULL );
    static_assert( offsetof( FIntegratorParams, RussianRouletteDepth ) == 12ULL );
    static_assert( offsetof( FIntegratorParams, RayEpsilon ) == 16ULL );
    static_assert( offsetof( FIntegratorParams, MaxRadiance ) == 20ULL );
    static_assert( sizeof( FIntegratorParams ) == 32ULL );

    static_assert( offsetof( FSceneCounts, NodeCount ) == 0ULL );
    static_assert( offsetof( FSceneCounts, EmissiveCount ) == 12ULL );
    static_assert( sizeof( FSceneCounts ) == 16ULL );

    static_assert( offsetof( FResolveParams, InternalExtentX ) == 0ULL );
    static_assert( offsetof( FResolveParams, RenderScale ) == 8ULL );
    static_assert( offsetof( FResolveParams, Exposure ) == 12ULL );
    static_assert( sizeof( FResolveParams ) == 16ULL );

    static_assert( offsetof( FFrameParams, Camera ) == 0ULL );
    static_assert( offsetof( FFrameParams, Sun ) == 64ULL );
    static_assert( offsetof( FFrameParams, Sky ) == 96ULL );
    static_assert( offsetof( FFrameParams, Clouds ) == 144ULL );
    static_assert( offsetof( FFrameParams, Integrator ) == 176ULL );
    static_assert( offsetof( FFrameParams, Scene ) == 208ULL );
    static_assert( offsetof( FFrameParams, Resolve ) == 224ULL );
    static_assert( sizeof( FFrameParams ) == 240ULL );

    /**
     * Scene buffers (std430, one storage buffer each)
     */

    struct FBvhNode final
    {
        Maths::FVec3f BoundsMin;
        UInt32        FirstChildOrTriangle = 0U;
        Maths::FVec3f BoundsMax;
        UInt32        TriangleCount = 0U;
    };

    struct FPackedTriangle final
    {
        Maths::FVec3f Vertex0;
        UInt32        SurfaceIndex = 0U;
        Maths::FVec3f Vertex1;
        Float32       PaddingVertex1 = 0.0F;
        Maths::FVec3f Vertex2;
        Float32       PaddingVertex2 = 0.0F;
    };

    struct FPackedNormal final
    {
        Maths::FVec3f Normal;
        Float32       Padding = 0.0F;
    };

    struct FPackedSurface final
    {
        Maths::FVec3f BaseColor;
        Float32       Metallic = 0.0F;
        Maths::FVec3f Emission;
        Float32       EmissionStrength = 0.0F;
        Float32       Roughness        = 0.5F;
        Float32       Transmission     = 0.0F;
        Float32       Ior              = 1.5F;
        Float32       Clearcoat        = 0.0F;
    };

    struct FPackedEmissive final
    {
        UInt32  TriangleIndex = 0U;
        Float32 Area          = 0.0F;
        Float32 PaddingA      = 0.0F;
        Float32 PaddingB      = 0.0F;
    };

    static_assert( offsetof( FBvhNode, BoundsMin ) == 0ULL );
    static_assert( offsetof( FBvhNode, FirstChildOrTriangle ) == 12ULL );
    static_assert( offsetof( FBvhNode, BoundsMax ) == 16ULL );
    static_assert( offsetof( FBvhNode, TriangleCount ) == 28ULL );
    static_assert( sizeof( FBvhNode ) == 32ULL );

    static_assert( offsetof( FPackedTriangle, Vertex0 ) == 0ULL );
    static_assert( offsetof( FPackedTriangle, SurfaceIndex ) == 12ULL );
    static_assert( offsetof( FPackedTriangle, Vertex1 ) == 16ULL );
    static_assert( offsetof( FPackedTriangle, Vertex2 ) == 32ULL );
    static_assert( sizeof( FPackedTriangle ) == 48ULL );

    static_assert( offsetof( FPackedNormal, Normal ) == 0ULL );
    static_assert( sizeof( FPackedNormal ) == 16ULL );

    static_assert( offsetof( FPackedSurface, BaseColor ) == 0ULL );
    static_assert( offsetof( FPackedSurface, Metallic ) == 12ULL );
    static_assert( offsetof( FPackedSurface, Emission ) == 16ULL );
    static_assert( offsetof( FPackedSurface, EmissionStrength ) == 28ULL );
    static_assert( offsetof( FPackedSurface, Roughness ) == 32ULL );
    static_assert( offsetof( FPackedSurface, Transmission ) == 36ULL );
    static_assert( offsetof( FPackedSurface, Ior ) == 40ULL );
    static_assert( offsetof( FPackedSurface, Clearcoat ) == 44ULL );
    static_assert( sizeof( FPackedSurface ) == 48ULL );

    static_assert( offsetof( FPackedEmissive, TriangleIndex ) == 0ULL );
    static_assert( offsetof( FPackedEmissive, Area ) == 4ULL );
    static_assert( sizeof( FPackedEmissive ) == 16ULL );

} // namespace PathTracing

} // namespace Lumen
