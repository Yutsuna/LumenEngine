/**
 * @file RenderAssetRegistry.cpp
 * @brief Implements control-time geometry upload and sorted asset storage.
 */

#include <Renderer/Frame/RenderAssetRegistry.hpp>
#include <Renderer/Frame/RenderScopedUploadRange.hpp>

#include <Algo/Any.hpp>
#include <Algo/Find.hpp>

#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIUploadAllocator.hpp>
#include <RHI/Memory/RHIMemoryClass.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Resources/RHIBufferDesc.hpp>
#include <RHI/Resources/RHIResourceUsage.hpp>
#include <RHI/Types/RHIError.hpp>
#include <RHI/Types/RHIResourceState.hpp>
#include <RHI/Utilities/RHICheckedMath.hpp>

#include <cstring>
#include <limits>
#include <utility>

namespace
{

/** @brief Squared-length floor: a shorter normal would normalize into a NaN/black pixel in PT. */
inline constexpr Lumen::Float32 MinimumNormalLengthSquared = 1.0e-12F;

/* */

/**
 * @return True when the descriptor carries a valid id and the shared span validation passes.
 * @details Second (render-thread) barrier: the shared core ValidateRenderGeometry is the first
 *          barrier at the provider boundary; this check additionally requires a valid identity
 *          (duplicates and capacity are enforced by Register itself).
 */
Lumen::Bool IsValidGeometry ( const Lumen::FRenderGeometryAssetDesc &InDesc ) noexcept
{
    return InDesc.Id.IsValid() and
           Lumen::ValidateRenderGeometry(
               { .Positions = InDesc.Positions, .Colors = InDesc.Colors, .Normals = InDesc.Normals, .Indices = InDesc.Indices } )
               .HasValue();
}

/* */

/** @brief Stages geometry through one copy submission and returns the resulting asset. */
Lumen::TExpected<Lumen::FRenderGeometryAsset, Lumen::RHI::FRHIError>
CreateGeometryAsset ( Lumen::RHI::IRHIDevice &InDevice,
                      Lumen::RHI::IRHIQueue &InQueue,
                      const Lumen::FRenderGeometryAssetDesc &InDesc,
                      const Lumen::UInt64 InVertexBytes,
                      const Lumen::UInt64 InIndexBytes,
                      const Lumen::UInt32 InVertexCount,
                      const Lumen::UInt32 InIndexCount ) noexcept
{
    LUMEN_ASSERT( InVertexBytes == static_cast<Lumen::UInt64>( InVertexCount ) * sizeof( Lumen::FRenderGeometryVertex ) );

    const Lumen::UInt64 TotalBytes = InVertexBytes + InIndexBytes;
    LUMEN_EXPECT( UploadAllocator, InDevice.CreateUploadAllocator( TotalBytes ) );
    LUMEN_EXPECT( Staging, UploadAllocator->Allocate( Lumen::RHI::FRHIAllocationDesc{
                               .Size = TotalBytes, .Alignment = 16ULL, .MemoryClass = Lumen::RHI::ERHIMemoryClass::Upload } ) );

    Lumen::FScopedUploadRange UploadRange( UploadAllocator, std::move( Staging ) );
    const Lumen::RHI::FRHIUploadAllocation &Allocation = UploadRange.GetAllocation();

    /**
     * INFO: Interleave positions and colors into the uploaded vertex layout; a colorless
     *       descriptor uploads one white color per position.
     */

    Lumen::FRenderGeometryVertex *Vertices = reinterpret_cast<Lumen::FRenderGeometryVertex *>( Allocation.MappedData.data() );
    for ( Lumen::USize Index = 0ULL; Index < InDesc.Positions.size(); ++Index )
    {
        Vertices[Index] = Lumen::FRenderGeometryVertex{
            .Position = InDesc.Positions[Index],
            .Color    = InDesc.Colors.empty() ? Lumen::Maths::FVec3f{ 1.0F } : InDesc.Colors[Index],
        };
    }
    std::memcpy( Allocation.MappedData.data() + static_cast<Lumen::USize>( InVertexBytes ), InDesc.Indices.data(),
                 static_cast<Lumen::USize>( InIndexBytes ) );

    const Lumen::RHI::FRHIBufferDesc VertexDesc{ .Size         = InVertexBytes,
                                                 .Usage        = Lumen::RHI::ERHIResourceUsage::VertexBuffer |
                                                                 Lumen::RHI::ERHIResourceUsage::CopySource |
                                                                 Lumen::RHI::ERHIResourceUsage::CopyDestination,
                                                 .MemoryClass  = Lumen::RHI::ERHIMemoryClass::DeviceLocal,
                                                 .InitialState = Lumen::RHI::ERHIResourceState::Common };
    const Lumen::RHI::FRHIBufferDesc IndexDesc{ .Size         = InIndexBytes,
                                                .Usage        = Lumen::RHI::ERHIResourceUsage::IndexBuffer |
                                                                Lumen::RHI::ERHIResourceUsage::CopySource |
                                                                Lumen::RHI::ERHIResourceUsage::CopyDestination,
                                                .MemoryClass  = Lumen::RHI::ERHIMemoryClass::DeviceLocal,
                                                .InitialState = Lumen::RHI::ERHIResourceState::Common };

    LUMEN_EXPECT( VertexBuffer, InDevice.CreateBuffer( VertexDesc ) );
    LUMEN_EXPECT( IndexBuffer, InDevice.CreateBuffer( IndexDesc ) );
    LUMEN_EXPECT( CommandAllocator, InDevice.CreateCommandAllocator( InQueue.GetType() ) );
    LUMEN_EXPECT( CommandList, InDevice.CreateCommandList( CommandAllocator ) );

    LUMEN_TRY( CommandList->Begin() );
    LUMEN_TRY( CommandList->CopyBuffer( Allocation.Buffer, VertexBuffer, Lumen::RHI::FRHIBufferCopy{ .Size = InVertexBytes } ) );
    LUMEN_TRY( CommandList->CopyBuffer( Allocation.Buffer, IndexBuffer,
                                        Lumen::RHI::FRHIBufferCopy{ .SourceOffset = InVertexBytes, .Size = InIndexBytes } ) );
    LUMEN_TRY( CommandList->End() );

    const Lumen::UInt64 LastCompletedValue = InQueue.GetCompletedValue().Value;
    if ( LastCompletedValue == ~0ULL )
    {
        return Lumen::MakeUnexpected<Lumen::RHI::FRHIError>(
            Lumen::RHI::MakeRHIInvalidQueue( "Queue completion value cannot advance" ) );
    }

    Lumen::RHI::FRHISubmitDesc Submit;
    Submit.CommandLists.push_back( CommandList );
    Submit.Completion = { LastCompletedValue + 1ULL };
    LUMEN_TRY( InQueue.Submit( Submit ) );
    LUMEN_TRY( InQueue.Wait( Submit.Completion, 1.0 ) );
    LUMEN_TRY( CommandAllocator->Reset( InQueue.GetCompletedValue() ) );
    UploadRange.Free();

    Lumen::FRenderGeometryAsset Asset{ .Id           = InDesc.Id,
                                       .VertexBuffer = VertexBuffer,
                                       .IndexBuffer  = IndexBuffer,
                                       .VertexCount  = InVertexCount,
                                       .IndexCount   = InIndexCount,
                                       .IndexFormat  = Lumen::RHI::ERHIIndexFormat::Index32,
                                       .Normals      = {} };

    /**
     * INFO: Keep the authored normals CPU-side only: the path tracing pass flattens the scene
     *       from them, while the uploaded forward vertex layout stays position+color. Dropping
     *       them here would silently discard data already validated and copied by the caller.
     */

    Asset.Normals.assign( InDesc.Normals.begin(), InDesc.Normals.end() );
    return Asset;
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<void, Lumen::ERenderAssetError>
Lumen::ValidateRenderGeometry ( const Lumen::FRenderGeometrySpans &InSpans ) noexcept
{
    /**
     * INFO: Shape first: nonempty triangles whose optional colors and normals match the position
     *       count, with counts that fit the uploaded UInt32 index layout.
     */

    const Lumen::USize MaxCount = static_cast<Lumen::USize>( std::numeric_limits<Lumen::UInt32>::max() );
    if ( InSpans.Positions.size() < 3ULL or InSpans.Indices.size() < 3ULL or ( InSpans.Indices.size() % 3ULL ) != 0ULL or
         ( not InSpans.Colors.empty() and InSpans.Colors.size() != InSpans.Positions.size() ) or
         ( not InSpans.Normals.empty() and InSpans.Normals.size() != InSpans.Positions.size() ) or
         InSpans.Positions.size() > MaxCount or InSpans.Indices.size() > MaxCount )
    {
        return Lumen::MakeUnexpected( Lumen::ERenderAssetError::InvalidDesc );
    }

    /**
     * INFO: Every index must reference an existing position.
     */

    const Lumen::Bool bHasDanglingIndex =
        Lumen::Algo::AnyOf( InSpans.Indices, [&InSpans] ( const Lumen::UInt32 InIndex ) noexcept -> Lumen::Bool
    {
        return static_cast<Lumen::USize>( InIndex ) >= InSpans.Positions.size();
    } );
    if ( bHasDanglingIndex ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( Lumen::ERenderAssetError::InvalidDesc );
    }

    /**
     * INFO: Every authored normal must be finite and non-degenerate: "PT normalizes" would turn a
     *       zero/NaN normal into a black pixel, silently. IsFinite comes first so a NaN cannot pass
     *       the squared-length comparison.
     */

    const Lumen::Bool bHasInvalidNormal =
        Lumen::Algo::AnyOf( InSpans.Normals, [] ( const Lumen::Maths::FVec3f &InNormal ) noexcept -> Lumen::Bool
    {
        return not InNormal.IsFinite() or InNormal.LengthSquared() <= MinimumNormalLengthSquared;
    } );
    if ( bHasInvalidNormal ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( Lumen::ERenderAssetError::InvalidDesc );
    }
    return {};
}

/* */

Lumen::FRendererError Lumen::ConvertError ( Lumen::Internal::TErrorTag<Lumen::FRendererError> LUMEN_UNUSED InTag,
                                            const Lumen::ERenderAssetError InError ) noexcept
{
    switch ( InError )
    {
    case Lumen::ERenderAssetError::InvalidDesc:
        return { .Code    = Lumen::ERendererError::InvalidDesc,
                 .Message = "Geometry must be nonempty triangles referencing existing positions, with matching "
                            "optional colors and normals (finite, non-degenerate), and UInt32-fitting counts." };
    case Lumen::ERenderAssetError::CapacityExceeded:
        return { .Code = Lumen::ERendererError::CapacityExceeded, .Message = "Geometry asset capacity exceeded." };
    case Lumen::ERenderAssetError::RHIError:
        return { .Code = Lumen::ERendererError::RHIError, .Message = "Geometry asset operation failed in the backend." };
    }
    return { .Code = Lumen::ERendererError::RHIError, .Message = "Geometry asset operation failed." };
}

/* */

Lumen::FRenderAssetRegistry::FRenderAssetRegistry ( const USize InCapacity ) noexcept : Capacity( InCapacity )
{
    Assets.reserve( InCapacity );
}

/* */

Lumen::TExpected<void, Lumen::RHI::FRHIError> Lumen::FRenderAssetRegistry::Register (
    RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue, const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    const TOptional<UInt32> VertexCount = RHI::RHICheckedCast<UInt32>( InDesc.Positions.size() );
    const TOptional<UInt32> IndexCount  = RHI::RHICheckedCast<UInt32>( InDesc.Indices.size() );
    if ( not VertexCount or not IndexCount )
    {
        return MakeUnexpected( RHI::MakeRHIInvalidArgument( RHI::ERHIErrorCondition::Resource,
                                                            "Geometry position/index count exceeds the UInt32 range." ) );
    }
    if ( not IsValidGeometry( InDesc ) )
    {
        return MakeUnexpected( RHI::MakeRHIInvalidArgument(
            RHI::ERHIErrorCondition::Resource,
            "Geometry must be non-empty triangles referencing existing positions, with a valid asset id and "
            "matching optional colors." ) );
    }

    const TOptional<UInt64> VertexBytes =
        RHI::RHICheckedMultiply( static_cast<UInt64>( *VertexCount ), static_cast<UInt64>( sizeof( FRenderGeometryVertex ) ) );
    const TOptional<UInt64> IndexBytes =
        RHI::RHICheckedMultiply( static_cast<UInt64>( *IndexCount ), static_cast<UInt64>( sizeof( UInt32 ) ) );
    if ( not VertexBytes or not IndexBytes )
    {
        return MakeUnexpected( RHI::MakeRHIInvalidArgument( RHI::ERHIErrorCondition::Resource, "Geometry byte size overflow." ) );
    }
    if ( not RHI::RHICheckedAdd( *VertexBytes, *IndexBytes ) )
    {
        return MakeUnexpected( RHI::MakeRHIInvalidArgument( RHI::ERHIErrorCondition::Resource, "Geometry byte size overflow." ) );
    }

    const USize DuplicateIndex =
        static_cast<USize>( Algo::LowerBound( Assets, InDesc.Id, {}, &FRenderGeometryAsset::Id ) - Assets.begin() );
    if ( DuplicateIndex < Assets.size() and Assets[DuplicateIndex].Id == InDesc.Id )
    {
        return MakeUnexpected( RHI::MakeRHIInvalidArgument( RHI::ERHIErrorCondition::Resource, "Duplicate geometry asset id." ) );
    }
    if ( Assets.size() >= Capacity )
    {
        return MakeUnexpected(
            RHI::MakeRHIOutOfMemory( RHI::ERHIErrorCondition::Resource, "Geometry asset capacity exceeded." ) );
    }

    TExpected<FRenderGeometryAsset, RHI::FRHIError> Created =
        CreateGeometryAsset( InDevice, InQueue, InDesc, *VertexBytes, *IndexBytes, *VertexCount, *IndexCount );
    LUMEN_EXPECT( Asset, std::move( Created ) );

    Assets.insert( Assets.begin() + static_cast<ISize>( DuplicateIndex ), std::move( Asset ) );
    return {};
}

/* */

Lumen::Bool Lumen::FRenderAssetRegistry::Unregister ( const FRenderGeometryId InId ) noexcept
{
    const USize Index = static_cast<USize>( Algo::LowerBound( Assets, InId, {}, &FRenderGeometryAsset::Id ) - Assets.begin() );
    if ( Index >= Assets.size() or Assets.at( Index ).Id != InId ) [[unlikely]]
    {
        return false;
    }

    /**
     * INFO: Erasing destroys the shared buffer references here, on the render thread that owns
     *       the device; recorded command streams retain their own references until submission
     *       completes, so in-flight draws stay valid.
     */

    Assets.erase( Assets.begin() + static_cast<ISize>( Index ) );
    return true;
}

/* */

const Lumen::FRenderGeometryAsset *Lumen::FRenderAssetRegistry::Find ( const FRenderGeometryId InId ) const noexcept
{
    const USize Index = static_cast<USize>( Algo::LowerBound( Assets, InId, {}, &FRenderGeometryAsset::Id ) - Assets.begin() );

    if ( Index >= Assets.size() or Assets.at( Index ).Id != InId )
    {
        return nullptr;
    }
    return &Assets.at( Index );
}

/* */

Lumen::TSpan<const Lumen::FRenderGeometryAsset> Lumen::FRenderAssetRegistry::GetAssets () const noexcept
{
    return { Assets.data(), Assets.size() };
}

/* */

Lumen::USize Lumen::FRenderAssetRegistry::GetSize () const noexcept
{
    return Assets.size();
}

/* */

Lumen::USize Lumen::FRenderAssetRegistry::GetCapacity () const noexcept
{
    return Capacity;
}
