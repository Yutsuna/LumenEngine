/**
 * @file TemporalAccumulation.cpp
 * @brief Non-trivial comparison and view-state reset logic for temporal accumulation.
 */

#include <Renderer/PathTracing/TemporalAccumulation.hpp>

#include <Maths/Scalar.hpp>

#include <cstring>

/**
 * Private
 */

namespace
{

template <typename Type> inline Lumen::Bool BitwiseEqual ( const Type &InLeft, const Type &InRight ) noexcept
{
    return std::memcmp( &InLeft, &InRight, sizeof( Type ) ) == 0;
}

} // namespace

/**
 * Public
 */

Lumen::Bool Lumen::PathTracing::FPTViewKey::IsHistoryCompatible ( const FPTViewKey &InOther ) const noexcept
{
    if ( bHasActiveCamera != InOther.bHasActiveCamera or InternalExtent != InOther.InternalExtent or
         MaxBounces != InOther.MaxBounces or bAccumulate != InOther.bAccumulate or
         SkyOverride.HasValue() != InOther.SkyOverride.HasValue() )
    {
        return false;
    }
    if ( SkyOverride and not BitwiseEqual( *SkyOverride, *InOther.SkyOverride ) )
    {
        return false;
    }
    return BitwiseEqual( Projection, InOther.Projection );
}

/* */

Lumen::Bool Lumen::PathTracing::FPTViewKey::HasSameView ( const FPTViewKey &InOther ) const noexcept
{
    return BitwiseEqual( View, InOther.View );
}

/* */

Lumen::Bool Lumen::PathTracing::FTemporalAccumulationState::Apply ( const FPTViewKey &InViewKey,
                                                                    const Bool bInSceneChanged,
                                                                    const Bool bInAccumulate,
                                                                    const UInt32 InTargetSamples ) noexcept
{
    const Bool bDiscard = bForceReset or bInSceneChanged or not bHasView or not CachedView.IsHistoryCompatible( InViewKey );
    bLightingChanged    = not bDiscard and CachedView.EnvironmentGeneration != InViewKey.EnvironmentGeneration;
    if ( bDiscard )
    {
        SampleCount = 0U;
    }
    else
    {
        const UInt32 TargetBound = InTargetSamples == 0U ? CameraHistoryLimit : Maths::Max( InTargetSamples / 2U, 1U );
        if ( not CachedView.HasSameView( InViewKey ) )
        {
            SampleCount = Maths::Min( SampleCount, Maths::Min( CameraHistoryLimit, TargetBound ) );
        }
        if ( bLightingChanged )
        {
            SampleCount = Maths::Min( SampleCount, Maths::Min( LightingHistoryLimit, TargetBound ) );
        }
    }

    CachedView  = InViewKey;
    bHasView    = true;
    bForceReset = false;
    if ( not bInAccumulate )
    {
        SampleCount = 0U;
    }
    return bDiscard;
}
