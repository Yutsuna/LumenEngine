/**
 * @file RendererAssets.cpp
 * @brief Implements geometry registration and proxy synchronization.
 */

#include <Algo/Find.hpp>
#include <Core/EnumFlags.hpp>
#include <Logging/Logger.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RendererAssets.hpp>

#include <Rendering/RenderSnapshotView.hpp>
#include <String/StringUtils.hpp>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRendererAssets, "RendererAssets" );

/* */

/** @return Null when no material of the list has this id. */
const Lumen::FRenderMaterialAssetDesc *FindById ( const Lumen::TVector<Lumen::FRenderMaterialAssetDesc> &InMaterials,
                                                  const Lumen::FRenderMaterialId InId ) noexcept
{
    return Lumen::Algo::FindIf( InMaterials, [InId] ( const Lumen::FRenderMaterialAssetDesc &InMaterial ) noexcept -> Lumen::Bool
    {
        return InMaterial.Id == InId;
    } );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
CheckUniqueMaterial ( const Lumen::TVector<Lumen::FRenderMaterialAssetDesc> &InMaterials,
                      const Lumen::FRenderMaterialId InId ) noexcept
{
    if ( FindById( InMaterials, InId ) != nullptr ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc, "Duplicate material id." );
    }
    return {};
}

} // namespace

/**
 * Public
 */

Lumen::FOwnedGeometry::FOwnedGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept
    : Id( InDesc.Id ), Positions( InDesc.Positions.begin(), InDesc.Positions.end() ),
      Colors( InDesc.Colors.begin(), InDesc.Colors.end() ), Normals( InDesc.Normals.begin(), InDesc.Normals.end() ),
      Indices( InDesc.Indices.begin(), InDesc.Indices.end() )
{
    /* */
}

/* */

Lumen::FRenderGeometryAssetDesc Lumen::FOwnedGeometry::GetDesc () const noexcept
{
    return FRenderGeometryAssetDesc{ .Id = Id, .Positions = Positions, .Colors = Colors, .Normals = Normals, .Indices = Indices };
}

/* */

Lumen::FRendererAssets::FRendererAssets () noexcept : Proxies( 256ULL ), Assets( 64ULL )
{
    /* */
}

/* */

void Lumen::FRendererAssets::Reset ( const USize InProxyCapacity,
                                     const USize InAssetCapacity,
                                     const Bool bInRetainCpuGeometry ) noexcept
{
    Proxies       = FRenderProxyRegistry( InProxyCapacity );
    Assets        = FRenderAssetRegistry( InAssetCapacity, bInRetainCpuGeometry );
    AssetCapacity = InAssetCapacity;
    PendingGeometry.reserve( InAssetCapacity );
    /**
     * INFO: Pending materials deliberately survive Reset (like pending geometry): they were
     *       registered for this Start and activate right after it. Live materials do not.
     */
    PendingMaterials.reserve( InAssetCapacity );
    Materials.clear();
    Materials.reserve( InAssetCapacity );
    ++Revision;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererAssets::RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    /**
     * INFO: First barrier (control thread): identity and shared span validation. Pending
     *       storage is deliberately not capacity-gated here: the binding capacity is the
     *       session's, applied at Start (device registry + provider replay pre-check), so a
     *       session capacity above the historical 64 default replays completely.
     */

    LUMEN_TRY( InDesc.Validate() );
    PendingGeometry.emplace_back( InDesc );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRendererAssets::UploadPending ( RHI::IRHIDevice &InDevice,
                                                                                      RHI::IRHIQueue &InQueue ) noexcept
{
    for ( const FOwnedGeometry &Geometry : PendingGeometry )
    {
        /**
         * INFO: Registering the geometry asset. A failure names the asset identifier so the
         *       session-open diagnostic identifies the offending geometry, not just the phase.
         */

        const TExpected<void, RHI::FRHIError> Registered = Assets.Register( InDevice, InQueue, Geometry.GetDesc() );
        if ( not Registered ) [[unlikely]]
        {
            FRendererError Converted = ConvertError( Internal::TErrorTag<FRendererError>{}, std::move( Registered ).Error() );
            FString Message          = "Failed to upload geometry asset ";
            Message += ToString( Geometry.Id.GetValue() );
            Message += ": ";
            Message += Converted.Message;
            return MakeUnexpected( FRendererError{ .Code = Converted.Code, .Message = std::move( Message ) } );
        }
    }

    /**
     * INFO: Pending CPU copies are no longer needed once uploaded (path tracing sessions retain
     *       their CPU copies inside FRenderAssetRegistry directly).
     */
    PendingGeometry.clear();
    PendingGeometry.shrink_to_fit();
    ++Revision;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRendererAssets::UploadGeometryNow (
    RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue, const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    /**
     * INFO: Dynamic creation after Start uploads through the same device registry as the
     *       pre-Start pending path; only the entry point differs (no copy, already owned).
     */

    LUMEN_TRY( Assets.Register( InDevice, InQueue, InDesc ) );
    ++Revision;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererAssets::RegisterMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept
{
    /**
     * INFO: Live registration (render-thread drain): duplicates and capacity are rejected
     *       before any state changes.
     */

    LUMEN_TRY( InDesc.Validate() );
    LUMEN_TRY( CheckUniqueMaterial( Materials, InDesc.Id ) );
    if ( Materials.size() >= AssetCapacity ) [[unlikely]]
    {
        return RendererFailure( ERendererError::CapacityExceeded, "Material capacity exceeded." );
    }

    Materials.push_back( InDesc );
    ++Revision;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererAssets::RegisterPendingMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept
{
    /**
     * INFO: Pre-Start registration mirrors pending geometry: entries survive Reset and
     *       activate at Start, where the session capacity binds. Duplicate checks span
     *       live plus pending so activation can never collide afterward.
     */

    LUMEN_TRY( InDesc.Validate() );
    LUMEN_TRY( CheckUniqueMaterial( Materials, InDesc.Id ) );
    LUMEN_TRY( CheckUniqueMaterial( PendingMaterials, InDesc.Id ) );

    PendingMaterials.push_back( InDesc );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRendererAssets::ActivatePendingMaterials () noexcept
{
    /**
     * INFO: Activation is where the session capacity binds for pending materials (the session
     *       Reset has just applied it), mirroring geometry upload enforcement.
     */

    if ( Materials.size() + PendingMaterials.size() > AssetCapacity ) [[unlikely]]
    {
        return RendererFailure( ERendererError::CapacityExceeded, "Material capacity exceeded." );
    }

    for ( FRenderMaterialAssetDesc &Material : PendingMaterials )
    {
        Materials.push_back( std::move( Material ) );
    }
    PendingMaterials.clear();
    ++Revision;
    return {};
}

/* */

Lumen::Bool Lumen::FRendererAssets::ReleaseGeometry ( const FRenderGeometryId InId ) noexcept
{
    if ( Assets.Unregister( InId ) )
    {
        ++Revision;
        return true;
    }
    return false;
}

/* */

Lumen::Bool Lumen::FRendererAssets::ReleaseMaterial ( const FRenderMaterialId InId ) noexcept
{
    const FRenderMaterialAssetDesc *const Found = FindById( Materials, InId );
    if ( Found == nullptr )
    {
        return false;
    }
    Materials.erase( Materials.begin() + ( Found - Materials.data() ) );
    ++Revision;
    return true;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRendererAssets::SyncProxies ( const FRenderSnapshotView &InView,
                                                                                    UInt32 &OutRejectedCount ) noexcept
{
    FRenderProxyStats Stats;
    LUMEN_TRY( Proxies.Sync( InView.Meshes, InView.Transforms, InView.Header.SnapshotSequence, Stats ) );
    OutRejectedCount = Stats.Rejected;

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

const Lumen::FRenderGeometryAsset *Lumen::FRendererAssets::FindAsset ( const FRenderGeometryId InId ) const noexcept
{
    return Assets.Find( InId );
}

/* */

Lumen::TSpan<const Lumen::FRenderMaterialAssetDesc> Lumen::FRendererAssets::GetMaterials () const noexcept
{
    return { Materials.data(), Materials.size() };
}

/* */

const Lumen::FRenderMaterialAssetDesc *Lumen::FRendererAssets::FindMaterial ( const FRenderMaterialId InId ) const noexcept
{
    return FindById( Materials, InId );
}

/* */

Lumen::UInt64 Lumen::FRendererAssets::GetRevision () const noexcept
{
    return Revision;
}

/* */

const Lumen::FRenderGeometryAsset *Lumen::FDrawnGeometryLookup::Find ( const FRendererAssets &InAssets,
                                                                       const FRenderProxyEntry &InProxy ) noexcept
{
    const FRenderGeometryAsset *const Asset = InAssets.FindAsset( InProxy.GeometryId );
    const Bool bLogged                      = LastMissing and *LastMissing == InProxy.GeometryId;
    if ( Asset == nullptr and not bLogged ) [[unlikely]]
    {
        LastMissing.Emplace( InProxy.GeometryId );
        LUMEN_LOG_WARNING( LogRendererAssets, "Visible proxy references unregistered geometry asset {}: draw skipped.",
                           ToString( InProxy.GeometryId.GetValue() ) );
    }
    else if ( Asset != nullptr and bLogged )
    {
        LastMissing.Reset();
    }
    return Asset;
}

/* */

Lumen::TExpected<Lumen::TOptional<Lumen::FRenderTransformRecord>, Lumen::FRendererError>
Lumen::ResolveVisibleTransform ( const FRenderSnapshotView &InSnapshot, const FRenderProxyEntry &InProxy ) noexcept
{
    if ( not HasAnyFlags( InProxy.Flags, ERenderMeshFlags::Visible ) )
    {
        return TOptional<FRenderTransformRecord>{};
    }
    const TOptional<FRenderTransformRecord> Transform = InSnapshot.GetTransform( InProxy.TransformIndex );
    if ( not Transform or Transform->ProxyId != InProxy.ProxyId ) [[unlikely]]
    {
        return RendererFailure( ERendererError::GraphFailed, "A visible proxy has no transform in the current snapshot." );
    }
    if ( not HasAnyFlags( Transform->Flags, ERenderTransformFlags::Visible ) )
    {
        return TOptional<FRenderTransformRecord>{};
    }
    return Transform;
}
