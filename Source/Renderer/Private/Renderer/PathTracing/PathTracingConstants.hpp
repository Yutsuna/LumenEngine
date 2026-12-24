/**
 * @file PathTracingConstants.hpp
 * @brief CPU mirror of the path tracing GLSL contract.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Vec.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Templates/Array.hpp>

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

    inline constexpr USize SceneBufferSlotCount = static_cast<USize>( EPTSceneBufferSlot::Count );
    inline constexpr UInt32 MaxBvhDepth         = 32U;
    /** Mirror of LUMEN_PT_MAX_BOUNCES_LIMIT: largest FPathTracingDesc::MaxBounces. */
    inline constexpr UInt32 MaxBouncesLimit = 32U;
    /** Largest history limit a setting may ask for; the packed sample count of a pixel goes far beyond. */
    inline constexpr UInt32 HistorySampleLimit = 1024U;
    /** Largest number of emitter points a vertex may compare. */
    inline constexpr UInt32 MaxLightCandidates = 32U;

    /** Mirror of LUMEN_PT_SLOT_SIDE: a slot is one pixel of every block of this side; a frame traces one slot. */
    inline constexpr UInt32 SlotSide = 2U;
    /** Mirror of LUMEN_PT_SLOT_COUNT: after this many frames every pixel was traced once. */
    inline constexpr UInt32 SlotCount = SlotSide * SlotSide;

    /**
     * Most wavelet passes over the pixels of one slot, whose taps are 2, 4, 8 then 16 pixels apart: the kernel has no room
     * for a wider step. They alternate between two textures and end in the image, so their number is even.
     */
    inline constexpr UInt32 MaxCoarsePassCount = 4U;

    /**
     * Side in texels of the baked cloud noise: about 8 metres of the layer each. Reads are scattered, so what counts is
     * that the texture stays within the caches of the GPU.
     */
    inline constexpr UInt32 CloudNoiseSide = 512U;

    /** Mirror of LUMEN_PT_HISTORY_CAMERA_MOVED: the camera moved since the traced slot was last updated. */
    inline constexpr UInt32 HistoryFlagCameraMoved = 1U;
    /** Mirror of LUMEN_PT_HISTORY_LIGHTING_CHANGED: the sun, sky or clouds changed since that update. */
    inline constexpr UInt32 HistoryFlagLightingChanged = 2U;

    /** Mirror of LUMEN_PT_SLOTS_SETTLED: every slot was traced from the current camera, under the current light. */
    inline constexpr UInt32 SlotsFlagSettled = 1U;
    /** Mirror of LUMEN_PT_SLOTS_SMOOTH: the image shown blends the new sample with a smoothed history. */
    inline constexpr UInt32 SlotsFlagSmooth = 2U;
    /** Mirror of LUMEN_PT_SLOTS_COMPLETE: this frame traced every slot. */
    inline constexpr UInt32 SlotsFlagComplete = 4U;

    /** Mirror of the LUMEN_PT_BVH_LEAF_* encoding of a child reference. */
    inline constexpr UInt32 BvhLeafBit              = 0x80000000U;
    inline constexpr UInt32 BvhLeafCountShift       = 24U;
    inline constexpr UInt32 BvhLeafMaxTriangleCount = 0x7FU;
    inline constexpr UInt32 BvhLeafMaxFirstTriangle = 0xFFFFFFU;

    static_assert( SceneBufferSlotCount == static_cast<USize>( FRenderPathTracingShaderSet::ExpectedSceneBufferCount ),
                   "Scene buffer count must match the public shader contract." );
    static_assert( sizeof( Maths::FVec3f ) == 12ULL and alignof( Maths::FVec3f ) == 4ULL,
                   "std140/std430 vec3 packing relies on a 12-byte, 4-aligned vector" );

    /**
     * @struct FPTCameraParams
     * @brief Camera parameters for the path tracer; the shader derives Up as Right x Forward.
     */
    struct FPTCameraParams final
    {
        Maths::FVec3f Position;
        Float32 TanHalfFovY = 0.0F;
        Maths::FVec3f Forward;
        Float32 AspectRatio = 1.0F;
        Maths::FVec3f Right;
        Float32 PaddingRight = 0.0F;
    };

    /**
     * @struct FPTHistoryParams
     * @brief Camera of the previous image, and what the traced slot may keep of its history.
     */
    struct FPTHistoryParams final
    {
        Maths::FVec3f PreviousPosition;
        UInt32 HistoryCount = 0U;
        Maths::FVec3f PreviousForward;
        UInt32 Flags = 0U;
        Maths::FVec3f PreviousRight;
        Float32 PaddingRight = 0.0F;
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
        Float32 GroundScale = 1.0F;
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
        UInt32 MaxBounces           = 1U;
        UInt32 RussianRouletteDepth = 0U;
        UInt32 NodeCount            = 0U;
        UInt32 EmissiveCount        = 0U;
        Float32 RayEpsilon          = 0.0F;
        Float32 MaxRadiance         = 0.0F;
        Float32 EmissivePower       = 0.0F;
    };

    /**
     * @struct FPTSceneCounts
     * @brief CPU summary of the uploaded scene buffers, copied into the integrator parameters.
     */
    struct FPTSceneCounts final
    {
        UInt32 NodeCount      = 0U;
        UInt32 TriangleCount  = 0U;
        UInt32 SurfaceCount   = 0U;
        UInt32 EmissiveCount  = 0U;
        Float32 EmissivePower = 0.0F;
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
     * @struct FPTDenoiseParams
     * @brief Settings of the denoiser; the step and the first pass flag are rewritten before each wavelet pass.
     */
    struct FPTDenoiseParams final
    {
        Int32 Step             = 1;
        UInt32 bFirstPass      = 0U;
        Float32 LuminanceSigma = 0.0F;
        Float32 PaddingA       = 0.0F;
    };

    /**
     * @struct FPTSlotView
     * @brief Camera a slot was last traced from.
     */
    struct FPTSlotView final
    {
        Maths::FVec3f Position;
        Float32 PaddingPosition = 0.0F;
        Maths::FVec3f Forward;
        Float32 PaddingForward = 0.0F;
        Maths::FVec3f Right;
        Float32 PaddingRight = 0.0F;
    };

    /**
     * @struct FPTSlotParams
     * @brief State of every slot, and the one a dispatch works on; rewritten before each change of slot.
     */
    struct FPTSlotParams final
    {
        TArray<FPTSlotView, SlotCount> Views{};
        TArray<Int32, SlotCount> Copies{}; /**< Which of its two copies holds the current history of each slot. */
        Int32 Slot     = 0;
        Int32 NextCopy = 0; /**< Copy a reprojection of the slot writes. */
        UInt32 Round   = 0U;
        UInt32 Flags   = 0U;
    };

    /**
     * @struct FPTSamplingParams
     * @brief How the paths choose lights and widen the reflections they cannot sample well.
     */
    struct FPTSamplingParams final
    {
        Float32 SunShare       = 0.0F;
        UInt32 LightCandidates = 1U;
        Float32 Regularization = 0.0F;
        Float32 PaddingA       = 0.0F;
    };

    /**
     * @struct FPTFrameParams
     * @brief Frame parameters for the path tracer (std140, 496 bytes).
     */
    struct FPTFrameParams final
    {
        FPTCameraParams Camera;
        FPTHistoryParams History;
        FPTSunParams Sun;
        FPTSkyParams Sky;
        FPTCloudParams Clouds;
        FPTIntegratorParams Integrator;
        FPTResolveParams Resolve;
        FPTDenoiseParams Denoise;
        FPTSlotParams Slots;
        FPTSamplingParams Sampling;
    };

    static_assert( offsetof( FPTCameraParams, Position ) == 0ULL );
    static_assert( offsetof( FPTCameraParams, TanHalfFovY ) == 12ULL );
    static_assert( offsetof( FPTCameraParams, Forward ) == 16ULL );
    static_assert( offsetof( FPTCameraParams, AspectRatio ) == 28ULL );
    static_assert( offsetof( FPTCameraParams, Right ) == 32ULL );
    static_assert( sizeof( FPTCameraParams ) == 48ULL );

    static_assert( offsetof( FPTHistoryParams, PreviousPosition ) == 0ULL );
    static_assert( offsetof( FPTHistoryParams, HistoryCount ) == 12ULL );
    static_assert( offsetof( FPTHistoryParams, PreviousForward ) == 16ULL );
    static_assert( offsetof( FPTHistoryParams, Flags ) == 28ULL );
    static_assert( offsetof( FPTHistoryParams, PreviousRight ) == 32ULL );
    static_assert( sizeof( FPTHistoryParams ) == 48ULL );

    static_assert( offsetof( FPTSunParams, Direction ) == 0ULL );
    static_assert( offsetof( FPTSunParams, CosAngularRadius ) == 12ULL );
    static_assert( offsetof( FPTSunParams, Irradiance ) == 16ULL );
    static_assert( offsetof( FPTSunParams, SolidAngle ) == 28ULL );
    static_assert( sizeof( FPTSunParams ) == 32ULL );

    static_assert( offsetof( FPTSkyParams, ZenithRadiance ) == 0ULL );
    static_assert( offsetof( FPTSkyParams, HorizonRadiance ) == 16ULL );
    static_assert( offsetof( FPTSkyParams, GroundScale ) == 28ULL );
    static_assert( sizeof( FPTSkyParams ) == 32ULL );

    static_assert( offsetof( FPTCloudParams, Altitude ) == 0ULL );
    static_assert( offsetof( FPTCloudParams, Thickness ) == 4ULL );
    static_assert( offsetof( FPTCloudParams, Density ) == 8ULL );
    static_assert( offsetof( FPTCloudParams, Coverage ) == 12ULL );
    static_assert( offsetof( FPTCloudParams, WindOffset ) == 16ULL );
    static_assert( offsetof( FPTCloudParams, SeedOffset ) == 20ULL );
    static_assert( sizeof( FPTCloudParams ) == 32ULL );

    static_assert( offsetof( FPTIntegratorParams, SampleIndex ) == 0ULL );
    static_assert( offsetof( FPTIntegratorParams, MaxBounces ) == 4ULL );
    static_assert( offsetof( FPTIntegratorParams, RussianRouletteDepth ) == 8ULL );
    static_assert( offsetof( FPTIntegratorParams, NodeCount ) == 12ULL );
    static_assert( offsetof( FPTIntegratorParams, EmissiveCount ) == 16ULL );
    static_assert( offsetof( FPTIntegratorParams, RayEpsilon ) == 20ULL );
    static_assert( offsetof( FPTIntegratorParams, MaxRadiance ) == 24ULL );
    static_assert( offsetof( FPTIntegratorParams, EmissivePower ) == 28ULL );
    static_assert( sizeof( FPTIntegratorParams ) == 32ULL );

    static_assert( offsetof( FPTResolveParams, InternalExtentX ) == 0ULL );
    static_assert( offsetof( FPTResolveParams, RenderScale ) == 8ULL );
    static_assert( offsetof( FPTResolveParams, Exposure ) == 12ULL );
    static_assert( sizeof( FPTResolveParams ) == 16ULL );

    static_assert( offsetof( FPTDenoiseParams, Step ) == 0ULL );
    static_assert( offsetof( FPTDenoiseParams, bFirstPass ) == 4ULL );
    static_assert( offsetof( FPTDenoiseParams, LuminanceSigma ) == 8ULL );
    static_assert( sizeof( FPTDenoiseParams ) == 16ULL );

    static_assert( offsetof( FPTSlotView, Position ) == 0ULL );
    static_assert( offsetof( FPTSlotView, Forward ) == 16ULL );
    static_assert( offsetof( FPTSlotView, Right ) == 32ULL );
    static_assert( sizeof( FPTSlotView ) == 48ULL );

    static_assert( offsetof( FPTSlotParams, Views ) == 0ULL );
    static_assert( offsetof( FPTSlotParams, Copies ) == 192ULL );
    static_assert( offsetof( FPTSlotParams, Slot ) == 208ULL );
    static_assert( offsetof( FPTSlotParams, NextCopy ) == 212ULL );
    static_assert( offsetof( FPTSlotParams, Round ) == 216ULL );
    static_assert( offsetof( FPTSlotParams, Flags ) == 220ULL );
    static_assert( sizeof( FPTSlotParams ) == 224ULL );

    static_assert( offsetof( FPTSamplingParams, SunShare ) == 0ULL );
    static_assert( offsetof( FPTSamplingParams, LightCandidates ) == 4ULL );
    static_assert( offsetof( FPTSamplingParams, Regularization ) == 8ULL );
    static_assert( sizeof( FPTSamplingParams ) == 16ULL );

    static_assert( offsetof( FPTFrameParams, Camera ) == 0ULL );
    static_assert( offsetof( FPTFrameParams, History ) == 48ULL );
    static_assert( offsetof( FPTFrameParams, Sun ) == 96ULL );
    static_assert( offsetof( FPTFrameParams, Sky ) == 128ULL );
    static_assert( offsetof( FPTFrameParams, Clouds ) == 160ULL );
    static_assert( offsetof( FPTFrameParams, Integrator ) == 192ULL );
    static_assert( offsetof( FPTFrameParams, Resolve ) == 224ULL );
    static_assert( offsetof( FPTFrameParams, Denoise ) == 240ULL );
    static_assert( offsetof( FPTFrameParams, Slots ) == 256ULL );
    static_assert( offsetof( FPTFrameParams, Sampling ) == 480ULL );
    static_assert( sizeof( FPTFrameParams ) == FRenderPathTracingShaderSet::ExpectedInlineConstantBytes );

    /**
     * @struct FPTBvhNode
     * @brief BVH node as the CPU builds and queries it; the shaders read FPTPackedBvhNode instead.
     */
    struct FPTBvhNode final
    {
        Maths::FVec3f BoundsMin;
        UInt32 FirstChildOrTriangle = 0U;
        Maths::FVec3f BoundsMax;
        UInt32 TriangleCount = 0U;
    };

    /**
     * @struct FPTPackedBvhNode
     * @brief Inner BVH node as the shaders read it: the bounds of both children and what they refer to.
     * @details A child is another inner node, or a leaf (BvhLeafBit) naming its triangles directly.
     */
    struct FPTPackedBvhNode final
    {
        Maths::FVec3f LeftMin;
        UInt32 LeftChild = 0U;
        Maths::FVec3f LeftMax;
        UInt32 RightChild = 0U;
        Maths::FVec3f RightMin;
        Float32 PaddingRightMin = 0.0F;
        Maths::FVec3f RightMax;
        Float32 PaddingRightMax = 0.0F;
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
     * @brief One emissive triangle and its share of the scene's emitted power, for power-proportional sampling.
     * @details Cdf is the running sum of Probability up to and including this entry (the last one is 1).
     */
    struct FPTPackedEmissive final
    {
        UInt32 TriangleIndex = 0U;
        Float32 Area         = 0.0F;
        Float32 Cdf          = 0.0F;
        Float32 Probability  = 0.0F;
    };

    static_assert( offsetof( FPTBvhNode, BoundsMin ) == 0ULL );
    static_assert( offsetof( FPTBvhNode, FirstChildOrTriangle ) == 12ULL );
    static_assert( offsetof( FPTBvhNode, BoundsMax ) == 16ULL );
    static_assert( offsetof( FPTBvhNode, TriangleCount ) == 28ULL );
    static_assert( sizeof( FPTBvhNode ) == 32ULL );

    static_assert( offsetof( FPTPackedBvhNode, LeftMin ) == 0ULL );
    static_assert( offsetof( FPTPackedBvhNode, LeftChild ) == 12ULL );
    static_assert( offsetof( FPTPackedBvhNode, LeftMax ) == 16ULL );
    static_assert( offsetof( FPTPackedBvhNode, RightChild ) == 28ULL );
    static_assert( offsetof( FPTPackedBvhNode, RightMin ) == 32ULL );
    static_assert( offsetof( FPTPackedBvhNode, RightMax ) == 48ULL );
    static_assert( sizeof( FPTPackedBvhNode ) == 64ULL );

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
    static_assert( offsetof( FPTPackedEmissive, Cdf ) == 8ULL );
    static_assert( offsetof( FPTPackedEmissive, Probability ) == 12ULL );
    static_assert( sizeof( FPTPackedEmissive ) == 16ULL );

} // namespace PathTracing

} // namespace Lumen
