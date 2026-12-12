/**
 * @file TemporalAccumulation.cpp
 * @brief Non-trivial comparison and view-state reset logic for temporal accumulation.
 */

#include <Renderer/PathTracing/TemporalAccumulation.hpp>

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

Lumen::Bool Lumen::PathTracing::FPTViewKey::operator==( const FPTViewKey &InOther ) const noexcept
{
    if ( bHasActiveCamera != InOther.bHasActiveCamera or EnvironmentGeneration != InOther.EnvironmentGeneration or
         InternalExtent != InOther.InternalExtent or MaxBounces != InOther.MaxBounces or bAccumulate != InOther.bAccumulate or
         not BitwiseEqual( Exposure, InOther.Exposure ) or SkyOverride.HasValue() != InOther.SkyOverride.HasValue() )
    {
        return false;
    }
    if ( SkyOverride and not BitwiseEqual( *SkyOverride, *InOther.SkyOverride ) )
    {
        return false;
    }
    return BitwiseEqual( View, InOther.View ) and BitwiseEqual( Projection, InOther.Projection );
}

/* */

Lumen::Bool Lumen::PathTracing::FTemporalAccumulationState::Apply ( const FPTViewKey &InViewKey,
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
