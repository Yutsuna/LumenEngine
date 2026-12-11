/**
 * @file EngineAssetRegistry.cpp
 * @brief Implements the provider-owned CPU registry behind the geometry/material leases.
 */

#include <Engine/Modules/EngineAssetRegistry.hpp>

#include <limits>

/**
 * Public
 */

Lumen::FCreateGeometryResult Lumen::Runtime::FEngineAssetRegistry::CreateGeometry ( const FGeometryDesc &InDesc ) noexcept
{
    /**
     * INFO: Validation precedes allocation, so a rejected descriptor consumes no identifier
     *       and leaves the dense slot mapping (slot = id - base) intact.
     */

    LUMEN_TRY( InDesc.Validate() );
    if ( NextGeometryId == std::numeric_limits<UInt64>::max() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::CapacityExceeded, "Geometry identifier space exhausted." );
    }

    TSharedPtr<Internal::FGeometryLeaseState> Entry{ MakeShared<Internal::FGeometryLeaseState>() };
    Entry->Id = FRenderGeometryId{ NextGeometryId };
    Entry->Positions.assign( InDesc.Positions.begin(), InDesc.Positions.end() );
    if ( not InDesc.Colors.empty() )
    {
        Entry->Colors.assign( InDesc.Colors.begin(), InDesc.Colors.end() );
    }
    if ( not InDesc.Normals.empty() )
    {
        Entry->Normals.assign( InDesc.Normals.begin(), InDesc.Normals.end() );
    }
    Entry->Indices.assign( InDesc.Indices.begin(), InDesc.Indices.end() );

    Geometries.push_back( Entry );
    ++NextGeometryId;
    return FGeometryHandle( Entry );
}

/* */

Lumen::FCreateMaterialResult
Lumen::Runtime::FEngineAssetRegistry::CreateMaterial ( Lumen::FString InQualifiedShaderName,
                                                       Lumen::TSharedPtr<const Lumen::FRenderShaderSet> InShaders,
                                                       Lumen::ERenderCullMode InCull,
                                                       Lumen::TOptional<Lumen::FSurfaceDesc> InSurface ) noexcept
{
    if ( InShaders.IsValid() == InSurface.HasValue() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "Material creation requires exactly one of a resolved shader set or a surface." );
    }
    if ( NextMaterialId == std::numeric_limits<UInt64>::max() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::CapacityExceeded, "Material identifier space exhausted." );
    }

    TSharedPtr<Internal::FMaterialLeaseState> Entry{ MakeShared<Internal::FMaterialLeaseState>() };
    Entry->Id                  = FRenderMaterialId{ NextMaterialId };
    Entry->QualifiedShaderName = std::move( InQualifiedShaderName );
    Entry->Shaders             = std::move( InShaders );
    Entry->Surface             = std::move( InSurface );
    Entry->Cull                = InCull;

    Materials.push_back( Entry );
    ++NextMaterialId;
    return FMaterialHandle( Entry );
}

/* */

Lumen::Runtime::FEngineAssetRegistry::FDrainedAssetIds Lumen::Runtime::FEngineAssetRegistry::DrainRetired () noexcept
{
    /**
     * INFO: Retirement is a flag on the shared state; erasing happens here, on the provider's
     *       drain points. Front slots advance the head and compact away in bulk, keeping the
     *       remaining slots dense in ascending identifier order.
     */

    FDrainedAssetIds Drained;
    for ( USize Index = GeometryHead; Index < Geometries.size(); ++Index )
    {
        TSharedPtr<Internal::FGeometryLeaseState> &Slot = Geometries[Index];
        if ( Slot.IsValid() and Slot->IsRetired() )
        {
            Drained.Geometries.push_back( Slot->Id );
            Slot.Reset();
        }
    }
    while ( GeometryHead < Geometries.size() and not Geometries[GeometryHead].IsValid() )
    {
        ++GeometryHead;
    }
    CompactGeometries();

    for ( USize Index = MaterialHead; Index < Materials.size(); ++Index )
    {
        TSharedPtr<Internal::FMaterialLeaseState> &Slot = Materials[Index];
        if ( Slot.IsValid() and Slot->IsRetired() )
        {
            Drained.Materials.push_back( Slot->Id );
            Slot.Reset();
        }
    }
    while ( MaterialHead < Materials.size() and not Materials[MaterialHead].IsValid() )
    {
        ++MaterialHead;
    }
    CompactMaterials();
    return Drained;
}

/* */

Lumen::TVector<Lumen::TSharedPtr<Lumen::Runtime::Internal::FGeometryLeaseState>>
Lumen::Runtime::FEngineAssetRegistry::GetLiveGeometries () const noexcept
{
    TVector<TSharedPtr<Internal::FGeometryLeaseState>> Live;
    for ( USize Index = GeometryHead; Index < Geometries.size(); ++Index )
    {
        const TSharedPtr<Internal::FGeometryLeaseState> &Slot = Geometries[Index];
        if ( Slot.IsValid() and not Slot->IsRetired() )
        {
            Live.push_back( Slot );
        }
    }
    return Live;
}

/* */

Lumen::TVector<Lumen::TSharedPtr<Lumen::Runtime::Internal::FMaterialLeaseState>>
Lumen::Runtime::FEngineAssetRegistry::GetLiveMaterials () const noexcept
{
    TVector<TSharedPtr<Internal::FMaterialLeaseState>> Live;
    for ( USize Index = MaterialHead; Index < Materials.size(); ++Index )
    {
        const TSharedPtr<Internal::FMaterialLeaseState> &Slot = Materials[Index];
        if ( Slot.IsValid() and not Slot->IsRetired() )
        {
            Live.push_back( Slot );
        }
    }
    return Live;
}

/* */

void Lumen::Runtime::FEngineAssetRegistry::Clear () noexcept
{
    Geometries.clear();
    GeometryHead = 0ULL;
    Materials.clear();
    MaterialHead = 0ULL;
}

/**
 * Private
 */

void Lumen::Runtime::FEngineAssetRegistry::CompactGeometries () noexcept
{
    if ( GeometryHead >= 64ULL and GeometryHead * 2ULL >= Geometries.size() )
    {
        Geometries.erase( Geometries.begin(), Geometries.begin() + static_cast<ISize>( GeometryHead ) );
        GeometryBaseId += static_cast<UInt64>( GeometryHead );
        GeometryHead = 0ULL;
    }
}

/* */

void Lumen::Runtime::FEngineAssetRegistry::CompactMaterials () noexcept
{
    if ( MaterialHead >= 64ULL and MaterialHead * 2ULL >= Materials.size() )
    {
        Materials.erase( Materials.begin(), Materials.begin() + static_cast<ISize>( MaterialHead ) );
        MaterialBaseId += static_cast<UInt64>( MaterialHead );
        MaterialHead = 0ULL;
    }
}
