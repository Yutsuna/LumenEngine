/**
 * @file TemporalState.cpp
 * @brief Implements the jitter sequence and the tracking of temporal anti-aliasing.
 */

#include <Renderer/Raster/TemporalState.hpp>

#include <Maths/Scalar.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

/** @brief Term InIndex, from one, of the Halton sequence of base InBase, in (0, 1). */
Lumen::Float32 Halton ( Lumen::UInt32 InIndex, const Lumen::UInt32 InBase ) noexcept
{
    Lumen::Float32 Fraction = 1.0F;
    Lumen::Float32 Result   = 0.0F;
    while ( InIndex > 0U )
    {
        Fraction /= static_cast<Lumen::Float32>( InBase );
        Result += Fraction * static_cast<Lumen::Float32>( InIndex % InBase );
        InIndex /= InBase;
    }
    return Result;
}

/* */

Lumen::Bool IsCameraCut ( const Lumen::Lighting::FCameraParams &InPrevious,
                          const Lumen::Lighting::FCameraParams &InCurrent,
                          const Lumen::FTaaSettings &InSettings ) noexcept
{
    return ( InCurrent.Position - InPrevious.Position ).Length() > InSettings.CutDistance or
           InCurrent.Forward.Dot( InPrevious.Forward ) <
               Lumen::Maths::Cos( InSettings.CutAngle * Lumen::Maths::DegToRad<Lumen::Float32> );
}

} // namespace

/**
 * Public
 */

void Lumen::Raster::FTemporalState::Reset () noexcept
{
    bHistoryValid = false;
    bFramePending = false;
    PreviousWorlds.clear();
}

/* */

Lumen::Raster::FTemporalFrame Lumen::Raster::FTemporalState::Begin ( const Maths::FMat4x4f &InViewProjection,
                                                                     const Lighting::FCameraParams &InCamera,
                                                                     const FTaaSettings &InSettings,
                                                                     const RHI::FRHIExtent3D &InExtent ) noexcept
{
    PendingViewProjection = InViewProjection;
    PendingCamera         = InCamera;
    PendingWorlds.clear();
    bFramePending = true;

    const Bool bReuse   = bHistoryValid and not IsCameraCut( PreviousCamera, InCamera, InSettings );
    const UInt32 Sample = ImageCount % InSettings.JitterSamples + 1U;

    /**
     * INFO: Half a pixel at most on each side: a pixel is two units wide over its extent in normalized coordinates.
     */
    const Maths::FVec3f Shift{ ( Halton( Sample, 2U ) - 0.5F ) * 2.0F / static_cast<Float32>( InExtent.Width ),
                               ( Halton( Sample, 3U ) - 0.5F ) * 2.0F / static_cast<Float32>( InExtent.Height ), 0.0F };

    return FTemporalFrame{ .Jitter                 = Maths::FMat4x4f::Translate( Shift ),
                           .PreviousViewProjection = bReuse ? PreviousViewProjection : InViewProjection,
                           .bHistoryValid          = bReuse,
                           .HistoryIndex           = ImageCount % HistoryImageCount };
}

/* */

Lumen::Maths::FMat4x4f Lumen::Raster::FTemporalState::TrackWorld ( const FRenderProxyId InProxyId,
                                                                   const Maths::FMat4x4f &InWorld ) noexcept
{
    const UInt64 Key = InProxyId.GetValue();
    PendingWorlds.insert_or_assign( Key, InWorld );
    const auto Previous = PreviousWorlds.find( Key );
    return Previous != PreviousWorlds.end() ? Previous->second : InWorld;
}

/* */

void Lumen::Raster::FTemporalState::Commit () noexcept
{
    if ( not bFramePending )
    {
        return;
    }
    PreviousViewProjection = PendingViewProjection;
    PreviousCamera         = PendingCamera;
    std::swap( PreviousWorlds, PendingWorlds );
    bHistoryValid = true;
    bFramePending = false;
    ++ImageCount;
}
