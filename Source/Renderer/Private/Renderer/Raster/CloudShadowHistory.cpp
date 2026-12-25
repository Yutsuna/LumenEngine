/**
 * @file CloudShadowHistory.cpp
 * @brief Implements the weights the shadow of the clouds follows the light with.
 */

#include <Renderer/Raster/CloudShadowHistory.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

/** @brief Share of the past under which it changes no level of an 8 bit image. */
constexpr Lumen::Float32 VisibleShare = 1.0F / 256.0F;

} // namespace

/**
 * Public
 */

void Lumen::Raster::FCloudShadowHistory::Reset () noexcept
{
    Kept.Reset();
    Pending.Reset();
}

/* */

Lumen::TOptional<Lumen::Float32> Lumen::Raster::FCloudShadowHistory::Begin ( const UInt64 InGeneration,
                                                                             const UInt32 InImages ) noexcept
{
    Pending.Reset();
    const Bool bChanged = not Kept or Kept->Generation != InGeneration;
    if ( not bChanged and Kept->PastShare <= 0.0F )
    {
        return {};
    }

    const Float32 Weight    = 1.0F / static_cast<Float32>( InImages );
    const Float32 PastShare = ( bChanged ? 1.0F : Kept->PastShare ) * ( 1.0F - Weight );
    const Bool bReplaced    = not Kept or PastShare < VisibleShare;
    Pending.Emplace( FKeptShadow{ .Generation = InGeneration, .PastShare = bReplaced ? 0.0F : PastShare } );
    return TOptional<Float32>{ bReplaced ? 1.0F : Weight };
}

/* */

void Lumen::Raster::FCloudShadowHistory::Commit () noexcept
{
    if ( Pending )
    {
        Kept = std::move( Pending );
        Pending.Reset();
    }
}
