/**
 * @file TemporalAccumulation.inl
 * @brief Inline implementation of temporal accumulation state and exact scene/view keys.
 */

#pragma once

#include <Renderer/PathTracing/TemporalAccumulation.hpp>

#include <cstring>

/**
 * Private
 */

namespace
{

[[nodiscard]] inline Lumen::Bool MatricesBitEqual ( const Lumen::Maths::FMat4x4f &InA,
                                                    const Lumen::Maths::FMat4x4f &InB ) noexcept
{
    return std::memcmp( &InA, &InB, sizeof( Lumen::Maths::FMat4x4f ) ) == 0;
}

/* */

[[nodiscard]] inline Lumen::Bool FloatsBitEqual ( const Lumen::Float32 InA, const Lumen::Float32 InB ) noexcept
{
    return std::memcmp( &InA, &InB, sizeof( Lumen::Float32 ) ) == 0;
}

/* */

[[nodiscard]] inline Lumen::Bool Vec3BitEqual ( const Lumen::Maths::FVec3f &InA, const Lumen::Maths::FVec3f &InB ) noexcept
{
    return std::memcmp( &InA, &InB, sizeof( Lumen::Maths::FVec3f ) ) == 0;
}

/* */

[[nodiscard]] inline Lumen::Bool MeshRecordsEqual ( const Lumen::FRenderMeshRecord &InA,
                                                    const Lumen::FRenderMeshRecord &InB ) noexcept
{
    return InA.ProxyId == InB.ProxyId and InA.GeometryId == InB.GeometryId and InA.MaterialId == InB.MaterialId and
           InA.TransformIndex == InB.TransformIndex and InA.Flags == InB.Flags;
}

/* */

[[nodiscard]] inline Lumen::Bool TransformRecordsEqual ( const Lumen::FRenderTransformRecord &InA,
                                                         const Lumen::FRenderTransformRecord &InB ) noexcept
{
    return InA.ProxyId == InB.ProxyId and InA.Flags == InB.Flags and MatricesBitEqual( InA.WorldTransform, InB.WorldTransform );
}

} // namespace

/**
 * Public
 */

inline Lumen::Bool Lumen::PathTracing::FPTViewKey::operator==( const FPTViewKey &InOther ) const noexcept
{
    if ( bHasActiveCamera != InOther.bHasActiveCamera or EnvironmentGeneration != InOther.EnvironmentGeneration or
         InternalExtent != InOther.InternalExtent or MaxBounces != InOther.MaxBounces or bAccumulate != InOther.bAccumulate or
         not FloatsBitEqual( Exposure, InOther.Exposure ) or SkyOverride.HasValue() != InOther.SkyOverride.HasValue() )
    {
        return false;
    }
    if ( SkyOverride and not Vec3BitEqual( *SkyOverride, *InOther.SkyOverride ) )
    {
        return false;
    }
    return MatricesBitEqual( View, InOther.View ) and MatricesBitEqual( Projection, InOther.Projection );
}

/* */

inline Lumen::Bool
Lumen::PathTracing::FTemporalAccumulationState::UpdateSceneKey ( const TSpan<const FRenderMeshRecord> InMeshes,
                                                                 const TSpan<const FRenderTransformRecord> InTransforms,
                                                                 const UInt64 InAssetRevision ) noexcept
{
    Bool bChanged = not bHasScene or CachedAssetRevision != InAssetRevision or CachedMeshes.size() != InMeshes.size() or
                    CachedTransforms.size() != InTransforms.size();

    if ( not bChanged )
    {
        for ( USize Index = 0ULL; Index < InMeshes.size(); ++Index )
        {
            if ( not MeshRecordsEqual( CachedMeshes[Index], InMeshes[Index] ) )
            {
                bChanged = true;
                break;
            }
        }
    }
    if ( not bChanged )
    {
        for ( USize Index = 0ULL; Index < InTransforms.size(); ++Index )
        {
            if ( not TransformRecordsEqual( CachedTransforms[Index], InTransforms[Index] ) )
            {
                bChanged = true;
                break;
            }
        }
    }

    if ( not bChanged )
    {
        return false;
    }

    CachedMeshes.assign( InMeshes.begin(), InMeshes.end() );
    CachedTransforms.assign( InTransforms.begin(), InTransforms.end() );
    CachedAssetRevision = InAssetRevision;
    bHasScene           = true;
    return true;
}

/* */

inline Lumen::Bool Lumen::PathTracing::FTemporalAccumulationState::Apply ( const FPTViewKey &InViewKey,
                                                                           const Bool bInSceneChanged,
                                                                           const Bool bInAccumulate ) noexcept
{
    if ( bForceReset or bInSceneChanged or not bHasView or not( CachedView == InViewKey ) )
    {
        CachedView  = InViewKey;
        bHasView    = true;
        bForceReset = false;
        SampleCount = 0U;
        return true;
    }
    if ( not bInAccumulate )
    {
        SampleCount = 0U;
    }
    return false;
}

/* */

inline void Lumen::PathTracing::FTemporalAccumulationState::Commit ( const Bool bInAccumulate,
                                                                     const Bool bInTracedSample ) noexcept
{
    if ( not bInTracedSample )
    {
        return;
    }
    LastWrittenIndex = WriteIndex;
    WriteIndex       = 1U - WriteIndex;
    ++RngSeedCounter;
    if ( bInAccumulate )
    {
        ++SampleCount;
    }
    else
    {
        SampleCount = 1U;
    }
}

/* */

inline void Lumen::PathTracing::FTemporalAccumulationState::ForceReset () noexcept
{
    bForceReset = true;
    SampleCount = 0U;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetSampleCount () const noexcept
{
    return SampleCount;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetWriteIndex () const noexcept
{
    return WriteIndex;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetReadIndex () const noexcept
{
    return 1U - WriteIndex;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetLastWrittenIndex () const noexcept
{
    return LastWrittenIndex;
}

/* */

inline Lumen::UInt32 Lumen::PathTracing::FTemporalAccumulationState::GetRngSeedCounter () const noexcept
{
    return RngSeedCounter;
}
