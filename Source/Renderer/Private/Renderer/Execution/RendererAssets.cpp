/**
 * @file RendererAssets.cpp
 * @brief Implements geometry registration and proxy synchronization.
 */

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

Lumen::TExpected<void, Lumen::ERendererError>
Lumen::FRendererAssets::RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    if ( not InDesc.Id.IsValid() or InDesc.Positions.size() < 3U or InDesc.Indices.size() < 3U or
         PendingGeometry.size() >= AssetCapacity )
    {
        return MakeUnexpected( ERendererError::InvalidDesc );
    }

    /**
     * INFO: Reserving space for the pending geometry.
     */

    FPendingGeometry Geometry;
    Geometry.Id = InDesc.Id;
    Geometry.Positions.assign( InDesc.Positions.begin(), InDesc.Positions.end() );
    Geometry.Indices.assign( InDesc.Indices.begin(), InDesc.Indices.end() );
    PendingGeometry.push_back( std::move( Geometry ) );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRendererAssets::UploadPending ( RHI::IRHIDevice &InDevice,
                                                                                      RHI::IRHIQueue &InQueue ) noexcept
{
    for ( const FPendingGeometry &Geometry : PendingGeometry )
    {

        /**
         * INFO: Reserving space for the pending geometry.
         */

        const TSpan<const Maths::FVec3f> Positions = { Geometry.Positions.data(), Geometry.Positions.size() };
        const TSpan<const UInt32> Indices          = { Geometry.Indices.data(), Geometry.Indices.size() };
        const FRenderGeometryAssetDesc Desc        = {
            .Id        = Geometry.Id,
            .Positions = Positions,
            .Indices   = Indices,
        };

        /**
         * INFO: Registering the geometry asset.
         */

        const TExpected<void, ERenderAssetError> AssetResult = Assets.Register( InDevice, InQueue, Desc );
        if ( not AssetResult ) [[unlikely]]
        {
            return MakeUnexpected( ERendererError::GeometryFailed );
        }
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRendererAssets::SyncProxies ( const FRenderSnapshotView &InView ) noexcept
{
    FRenderProxyStats Stats;
    const TExpected<void, ERenderProxyError> SyncResult =
        Proxies.Sync( InView.Meshes, InView.Transforms, InView.Header.SnapshotSequence, Stats );

    if ( not SyncResult ) [[unlikely]]
    {
        return MakeUnexpected( ERendererError::CapacityExceeded );
    }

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
