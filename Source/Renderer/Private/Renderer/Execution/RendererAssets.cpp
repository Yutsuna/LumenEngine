/**
 * @file RendererAssets.cpp
 * @brief Implements geometry registration and proxy synchronization.
 */

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RendererAssets.hpp>

#include <Rendering/RenderSnapshotView.hpp>

/**
 * Public
 */

Lumen::FRendererAssets::FRendererAssets () noexcept : Proxies( 256ULL ), Assets( 64ULL )
{
    /* */
}

/* */

void Lumen::FRendererAssets::Reset ( const USize InProxyCapacity, const USize InAssetCapacity ) noexcept
{
    Proxies       = FRenderProxyRegistry( InProxyCapacity );
    Assets        = FRenderAssetRegistry( InAssetCapacity );
    AssetCapacity = InAssetCapacity;
    PendingGeometry.reserve( InAssetCapacity );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererAssets::RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    if ( not InDesc.Id.IsValid() or InDesc.Positions.size() < 3U or InDesc.Indices.size() < 3U or
         ( not InDesc.Colors.empty() and InDesc.Colors.size() != InDesc.Positions.size() ) or
         PendingGeometry.size() >= AssetCapacity )
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "Geometry registration requires a valid id, at least 3 positions/indices, matching optional "
                                "colors and pending capacity." );
    }

    /**
     * INFO: Reserving space for the pending geometry.
     */

    FPendingGeometry Geometry;
    Geometry.Id = InDesc.Id;
    Geometry.Positions.assign( InDesc.Positions.begin(), InDesc.Positions.end() );
    if ( not InDesc.Colors.empty() )
    {
        Geometry.Colors.assign( InDesc.Colors.begin(), InDesc.Colors.end() );
    }
    Geometry.Indices.assign( InDesc.Indices.begin(), InDesc.Indices.end() );
    PendingGeometry.push_back( std::move( Geometry ) );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRendererAssets::UploadPending ( RHI::IRHIDevice &InDevice,
                                                                                      RHI::IRHIQueue &InQueue ) noexcept
{
    for ( const FPendingGeometry &Geometry : PendingGeometry )
    {

        /**
         * INFO: Reserving space for the pending geometry.
         */

        const TSpan<const Maths::FVec3f> Positions = { Geometry.Positions.data(), Geometry.Positions.size() };
        const TSpan<const Maths::FVec3f> Colors    = { Geometry.Colors.data(), Geometry.Colors.size() };
        const TSpan<const UInt32> Indices          = { Geometry.Indices.data(), Geometry.Indices.size() };
        const FRenderGeometryAssetDesc Desc        = {
            .Id        = Geometry.Id,
            .Positions = Positions,
            .Colors    = Colors,
            .Indices   = Indices,
        };

        /**
         * INFO: Registering the geometry asset.
         */

        LUMEN_TRY_EXPECT_ERROR( Assets.Register( InDevice, InQueue, Desc ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRendererAssets::SyncProxies ( const FRenderSnapshotView &InView ) noexcept
{
    FRenderProxyStats Stats;
    LUMEN_TRY_EXPECT_ERROR( Proxies.Sync( InView.Meshes, InView.Transforms, InView.Header.SnapshotSequence, Stats ) );

    return {};
}

/* */

Lumen::TSpan<const Lumen::FRenderProxyEntry> Lumen::FRendererAssets::GetEntries () const noexcept
{
    return Proxies.GetEntries();
}

/* */

Lumen::USize Lumen::FRendererAssets::GetSize () const noexcept
{
    return Proxies.GetSize();
}

/* */

const Lumen::FRenderGeometryAsset *Lumen::FRendererAssets::FindAsset ( const FRenderAssetId InId ) const noexcept
{
    return Assets.Find( InId );
}
