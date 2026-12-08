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
#include <utility>

namespace
{

/** @return True when indices form nonempty triangles that reference existing positions. */
Lumen::Bool IsValidGeometry ( const Lumen::FRenderGeometryAssetDesc &InDesc ) noexcept
{

    /**
     * INFO: A geometry is invalid if its shape is not a nonempty triangle.
     */

    if ( not InDesc.Id.IsValid() or InDesc.Positions.size() < 3ULL or InDesc.Indices.size() < 3ULL or
         ( InDesc.Indices.size() % 3ULL ) != 0ULL or
         ( not InDesc.Colors.empty() and InDesc.Colors.size() != InDesc.Positions.size() ) )
    {
        return false;
    }

    /**
     * INFO: A geometry is invalid if any index references a position that does not exist.
     */

    return not Lumen::Algo::AnyOf( InDesc.Indices, [&InDesc] ( const Lumen::UInt32 InIndex ) noexcept -> Lumen::Bool
    {
        return static_cast<Lumen::USize>( InIndex ) >= InDesc.Positions.size();
    } );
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

    LUMEN_TRY_EXPECT_ERROR( CommandList->Begin() );
    LUMEN_TRY_EXPECT_ERROR(
        CommandList->CopyBuffer( Allocation.Buffer, VertexBuffer, Lumen::RHI::FRHIBufferCopy{ .Size = InVertexBytes } ) );
    LUMEN_TRY_EXPECT_ERROR( CommandList->CopyBuffer(
        Allocation.Buffer, IndexBuffer, Lumen::RHI::FRHIBufferCopy{ .SourceOffset = InVertexBytes, .Size = InIndexBytes } ) );
    LUMEN_TRY_EXPECT_ERROR( CommandList->End() );

    const Lumen::UInt64 LastCompletedValue = InQueue.GetCompletedValue().Value;
    if ( LastCompletedValue == ~0ULL )
    {
        return Lumen::MakeUnexpected<Lumen::RHI::FRHIError>(
            Lumen::RHI::MakeRHIInvalidQueue( "Queue completion value cannot advance" ) );
    }

    Lumen::RHI::FRHISubmitDesc Submit;
    Submit.CommandLists.push_back( CommandList );
    Submit.Completion = { LastCompletedValue + 1ULL };
    LUMEN_TRY_EXPECT_ERROR( InQueue.Submit( Submit ) );
    LUMEN_TRY_EXPECT_ERROR( InQueue.Wait( Submit.Completion, 1.0 ) );
    LUMEN_TRY_EXPECT_ERROR( CommandAllocator->Reset( InQueue.GetCompletedValue() ) );
    UploadRange.Free();

    return Lumen::FRenderGeometryAsset{ .Id           = InDesc.Id,
                                        .VertexBuffer = VertexBuffer,
                                        .IndexBuffer  = IndexBuffer,
                                        .VertexCount  = InVertexCount,
                                        .IndexCount   = InIndexCount,
                                        .IndexFormat  = Lumen::RHI::ERHIIndexFormat::Index32 };
}

} // namespace

/**
 * Public
 */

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

const Lumen::FRenderGeometryAsset *Lumen::FRenderAssetRegistry::Find ( const FRenderAssetId InId ) const noexcept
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
