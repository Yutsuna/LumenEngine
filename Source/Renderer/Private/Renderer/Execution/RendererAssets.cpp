/**
 * @file RendererAssets.cpp
 * @brief Implements geometry registration and proxy synchronization.
 */

#include <Core/EnumFlags.hpp>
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

Lumen::TExpected<void, Lumen::FRendererError> ValidateMaterialDesc ( const Lumen::FRenderMaterialAssetDesc &InDesc ) noexcept
{
    if ( not InDesc.Id.IsValid() or InDesc.Shaders.IsValid() == InDesc.Surface.HasValue() ) [[unlikely]]
    {
        return Lumen::RendererFailure(
            Lumen::ERendererError::InvalidDesc,
            "Material registration requires a valid id and exactly one of a shader set or a surface." );
    }
    if ( InDesc.Surface )
    {
        LUMEN_TRY( InDesc.Surface->Validate() );
    }

    switch ( InDesc.Cull )
    {
    case Lumen::ERenderCullMode::None:
    case Lumen::ERenderCullMode::Front:
    case Lumen::ERenderCullMode::Back:
        return {};
    default:
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Material culling mode is not a defined ERenderCullMode value." );
    }
}

} // namespace

/**
 * Public
 */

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

    if ( not InDesc.Id.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Geometry registration requires a valid geometry id." );
    }
    LUMEN_TRY( ValidateRenderGeometry(
        { .Positions = InDesc.Positions, .Colors = InDesc.Colors, .Normals = InDesc.Normals, .Indices = InDesc.Indices } ) );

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
    if ( not InDesc.Normals.empty() )
    {
        Geometry.Normals.assign( InDesc.Normals.begin(), InDesc.Normals.end() );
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
        const TSpan<const Maths::FVec3f> Positions = { Geometry.Positions.data(), Geometry.Positions.size() };
        const TSpan<const Maths::FVec3f> Colors    = { Geometry.Colors.data(), Geometry.Colors.size() };
        const TSpan<const Maths::FVec3f> Normals   = { Geometry.Normals.data(), Geometry.Normals.size() };
        const TSpan<const UInt32> Indices          = { Geometry.Indices.data(), Geometry.Indices.size() };
        const FRenderGeometryAssetDesc Desc        = {
            .Id        = Geometry.Id,
            .Positions = Positions,
            .Colors    = Colors,
            .Normals   = Normals,
            .Indices   = Indices,
        };

        /**
         * INFO: Registering the geometry asset. A failure names the asset identifier so the
         *       session-open diagnostic identifies the offending geometry, not just the phase.
         */

        const TExpected<void, RHI::FRHIError> Registered = Assets.Register( InDevice, InQueue, Desc );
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

    LUMEN_TRY( ValidateMaterialDesc( InDesc ) );

    for ( const FRenderMaterialAsset &Material : Materials )
    {
        if ( Material.Id == InDesc.Id ) [[unlikely]]
        {
            return RendererFailure( ERendererError::InvalidDesc, "Duplicate material id." );
        }
    }
    if ( Materials.size() >= AssetCapacity ) [[unlikely]]
    {
        return RendererFailure( ERendererError::CapacityExceeded, "Material capacity exceeded." );
    }

    Materials.push_back(
        FRenderMaterialAsset{ .Id = InDesc.Id, .Shaders = InDesc.Shaders, .Surface = InDesc.Surface, .Cull = InDesc.Cull } );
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

    LUMEN_TRY( ValidateMaterialDesc( InDesc ) );

    for ( const FRenderMaterialAsset &Material : Materials )
    {
        if ( Material.Id == InDesc.Id ) [[unlikely]]
        {
            return RendererFailure( ERendererError::InvalidDesc, "Duplicate material id." );
        }
    }
    for ( const FRenderMaterialAsset &Material : PendingMaterials )
    {
        if ( Material.Id == InDesc.Id ) [[unlikely]]
        {
            return RendererFailure( ERendererError::InvalidDesc, "Duplicate material id." );
        }
    }

    PendingMaterials.push_back(
        FRenderMaterialAsset{ .Id = InDesc.Id, .Shaders = InDesc.Shaders, .Surface = InDesc.Surface, .Cull = InDesc.Cull } );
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

    for ( FRenderMaterialAsset &Material : PendingMaterials )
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

Lumen::TOptional<Lumen::FRenderMaterialAsset> Lumen::FRendererAssets::ReleaseMaterial ( const FRenderMaterialId InId ) noexcept
{
    /**
     * INFO: The released value moves out to the caller (the forward-pass cache eviction on the
     *       same render thread); an unknown id releases nothing.
     */

    for ( USize Index = 0ULL; Index < Materials.size(); ++Index )
    {
        if ( Materials[Index].Id == InId )
        {
            FRenderMaterialAsset Released = std::move( Materials[Index] );
            Materials.erase( Materials.begin() + static_cast<ISize>( Index ) );
            ++Revision;
            return TOptional<FRenderMaterialAsset>( std::move( Released ) );
        }
    }
    return {};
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

Lumen::TSpan<const Lumen::FRenderMaterialAsset> Lumen::FRendererAssets::GetMaterials () const noexcept
{
    return { Materials.data(), Materials.size() };
}

/* */

const Lumen::FRenderMaterialAsset *Lumen::FRendererAssets::FindMaterial ( const FRenderMaterialId InId ) const noexcept
{
    for ( const FRenderMaterialAsset &Material : Materials )
    {
        if ( Material.Id == InId )
        {
            return &Material;
        }
    }
    return nullptr;
}

/* */

Lumen::UInt64 Lumen::FRendererAssets::GetRevision () const noexcept
{
    return Revision;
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
