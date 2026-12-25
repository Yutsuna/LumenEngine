/**
 * @file RenderAssetRegistry.cpp
 * @brief Implements control-time geometry upload and sorted asset storage.
 */

#include <Renderer/Frame/RenderAssetRegistry.hpp>
#include <Renderer/Frame/RenderScopedUploadRange.hpp>

#include <Algo/Any.hpp>
#include <Algo/Find.hpp>

#include <Maths/Scalar.hpp>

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

/**
 * Private
 */

namespace
{

[[nodiscard]] Lumen::USize GetAttributeOffset ( const Lumen::ERenderGeometryAttribute InAttribute ) noexcept
{
    switch ( InAttribute )
    {
    case Lumen::ERenderGeometryAttribute::Color:
        return offsetof( Lumen::FRenderGeometryVertex, Color );
    case Lumen::ERenderGeometryAttribute::Normal:
        return offsetof( Lumen::FRenderGeometryVertex, Normal );
    default:
        return offsetof( Lumen::FRenderGeometryVertex, Position );
    }
}

/* */

/**
 * @brief One normal per position, for a geometry that brings none: the area-weighted mean of the faces around it.
 * @details A position no face of non-zero area uses keeps a zero normal; the shading falls back to the face it draws.
 */
Lumen::TVector<Lumen::Maths::FVec3f> DeriveNormals ( const Lumen::FRenderGeometryAssetDesc &InDesc ) noexcept
{
    Lumen::TVector<Lumen::Maths::FVec3f> Normals( InDesc.Positions.size(), Lumen::Maths::FVec3f{} );
    for ( Lumen::USize Corner = 0ULL; Corner + 2ULL < InDesc.Indices.size(); Corner += 3ULL )
    {
        const Lumen::UInt32 First  = InDesc.Indices[Corner];
        const Lumen::UInt32 Second = InDesc.Indices[Corner + 1ULL];
        const Lumen::UInt32 Third  = InDesc.Indices[Corner + 2ULL];

        /**
         * INFO: The length of the cross product is twice the area, which weights the face.
         */
        const Lumen::Maths::FVec3f Face =
            ( InDesc.Positions[Second] - InDesc.Positions[First] ).Cross( InDesc.Positions[Third] - InDesc.Positions[First] );
        Normals[First]  = Normals[First] + Face;
        Normals[Second] = Normals[Second] + Face;
        Normals[Third]  = Normals[Third] + Face;
    }
    for ( Lumen::Maths::FVec3f &Normal : Normals )
    {
        Normal = Normal.NormalizeOr( Lumen::Maths::FVec3f{} );
    }
    return Normals;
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
                      const Lumen::UInt32 InIndexCount,
                      const Lumen::Bool bInRetainCpuData ) noexcept
{
    LUMEN_ASSERT( InVertexBytes == static_cast<Lumen::UInt64>( InVertexCount ) * sizeof( Lumen::FRenderGeometryVertex ) );

    const Lumen::UInt64 TotalBytes = InVertexBytes + InIndexBytes;
    LUMEN_EXPECT( UploadAllocator, InDevice.CreateUploadAllocator( TotalBytes ) );

    const Lumen::RHI::FRHIAllocationDesc AllocationDesc{
        .Size = TotalBytes, .Alignment = 16ULL, .MemoryClass = Lumen::RHI::ERHIMemoryClass::Upload };
    LUMEN_EXPECT( Staging, UploadAllocator->Allocate( AllocationDesc ) );

    Lumen::FScopedUploadRange UploadRange( UploadAllocator, std::move( Staging ) );
    const Lumen::RHI::FRHIUploadAllocation &Allocation = UploadRange.GetAllocation();

    /**
     * INFO: Interleave positions, colors and normals into the uploaded vertex layout; a colorless
     *       descriptor uploads one white color per position, one without normals derives them.
     */

    const Lumen::TVector<Lumen::Maths::FVec3f> Derived =
        InDesc.Normals.empty() ? DeriveNormals( InDesc ) : Lumen::TVector<Lumen::Maths::FVec3f>{};
    const Lumen::TSpan<const Lumen::Maths::FVec3f> Normals =
        InDesc.Normals.empty() ? Lumen::TSpan<const Lumen::Maths::FVec3f>{ Derived.data(), Derived.size() } : InDesc.Normals;

    Lumen::FRenderGeometryVertex *Vertices = reinterpret_cast<Lumen::FRenderGeometryVertex *>( Allocation.MappedData.data() );
    for ( Lumen::USize Index = 0ULL; Index < InDesc.Positions.size(); ++Index )
    {
        Vertices[Index] = Lumen::FRenderGeometryVertex{
            .Position = InDesc.Positions[Index],
            .Color    = InDesc.Colors.empty() ? Lumen::Maths::FVec3f{ 1.0F } : InDesc.Colors[Index],
            .Normal   = Normals[Index],
        };
    }
    std::memcpy( Allocation.MappedData.data() + static_cast<Lumen::USize>( InVertexBytes ), InDesc.Indices.data(),
                 static_cast<Lumen::USize>( InIndexBytes ) );

    const Lumen::RHI::FRHIBufferDesc VertexDesc = {
        .Size         = InVertexBytes,
        .Usage        = Lumen::RHI::ERHIResourceUsage::VertexBuffer | Lumen::RHI::ERHIResourceUsage::CopySource |
                        Lumen::RHI::ERHIResourceUsage::CopyDestination,
        .MemoryClass  = Lumen::RHI::ERHIMemoryClass::DeviceLocal,
        .InitialState = Lumen::RHI::ERHIResourceState::Common,
    };
    const Lumen::RHI::FRHIBufferDesc IndexDesc = {
        .Size         = InIndexBytes,
        .Usage        = Lumen::RHI::ERHIResourceUsage::IndexBuffer | Lumen::RHI::ERHIResourceUsage::CopySource |
                        Lumen::RHI::ERHIResourceUsage::CopyDestination,
        .MemoryClass  = Lumen::RHI::ERHIMemoryClass::DeviceLocal,
        .InitialState = Lumen::RHI::ERHIResourceState::Common,
    };

    LUMEN_EXPECT( VertexBuffer, InDevice.CreateBuffer( VertexDesc ) );
    LUMEN_EXPECT( IndexBuffer, InDevice.CreateBuffer( IndexDesc ) );
    LUMEN_EXPECT( CommandAllocator, InDevice.CreateCommandAllocator( InQueue.GetType() ) );
    LUMEN_EXPECT( CommandList, InDevice.CreateCommandList( CommandAllocator ) );

    LUMEN_TRY( CommandList->Begin() );
    LUMEN_TRY( CommandList->CopyBuffer( Allocation.Buffer, VertexBuffer, Lumen::RHI::FRHIBufferCopy{ .Size = InVertexBytes } ) );
    LUMEN_TRY( CommandList->CopyBuffer( Allocation.Buffer, IndexBuffer,
                                        Lumen::RHI::FRHIBufferCopy{ .SourceOffset = InVertexBytes, .Size = InIndexBytes } ) );
    LUMEN_TRY( CommandList->End() );

    /**
     * INFO: A geometry can be created while a frame is in flight; that frame already holds the next timeline value.
     */

    LUMEN_TRY( InQueue.WaitIdle() );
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

    Lumen::FRenderGeometryAsset Asset = {
        .Id           = InDesc.Id,
        .VertexBuffer = VertexBuffer,
        .IndexBuffer  = IndexBuffer,
        .VertexCount  = InVertexCount,
        .IndexCount   = InIndexCount,
        .IndexFormat  = Lumen::RHI::ERHIIndexFormat::Index32,
    };

    for ( const Lumen::Maths::FVec3f &Position : InDesc.Positions )
    {
        Asset.Bounds.Extend( Position );
    }

    /**
     * INFO: Retain CPU copies only for path tracing sessions so raster sessions carry zero
     *       duplicate CPU geometry storage.
     */
    if ( bInRetainCpuData )
    {
        Asset.Positions.assign( InDesc.Positions.begin(), InDesc.Positions.end() );
        Asset.Normals.assign( InDesc.Normals.begin(), InDesc.Normals.end() );
        Asset.Indices.assign( InDesc.Indices.begin(), InDesc.Indices.end() );
    }
    return Asset;
}

} // namespace

/**
 * Public
 */

Lumen::RHI::FRHIVertexLayout Lumen::MakeGeometryVertexLayout ( const TSpan<const ERenderGeometryAttribute> InAttributes ) noexcept
{
    RHI::FRHIVertexLayout Layout;
    if ( InAttributes.empty() )
    {
        return Layout;
    }
    Layout.Buffers.push_back( { .Slot   = 0U,
                                .Stride = static_cast<UInt32>( sizeof( FRenderGeometryVertex ) ),
                                .Rate   = RHI::ERHIVertexInputRate::Vertex } );
    for ( const ERenderGeometryAttribute Attribute : InAttributes )
    {
        Layout.Attributes.push_back( { .Location   = static_cast<UInt32>( Attribute ),
                                       .BufferSlot = 0U,
                                       .Format     = RHI::ERHIFormat::RGB32Float,
                                       .Offset     = static_cast<UInt32>( GetAttributeOffset( Attribute ) ) } );
    }
    return Layout;
}

/* */

Lumen::TExpected<void, Lumen::RHI::FRHIError> Lumen::RecordGeometryDraw ( RHI::IRHICommandList &InCommandList,
                                                                          const FRenderGeometryAsset &InGeometry ) noexcept
{
    LUMEN_TRY( InCommandList.SetVertexBuffer( 0U, InGeometry.VertexBuffer, 0U ) );
    LUMEN_TRY( InCommandList.SetIndexBuffer( InGeometry.IndexBuffer, 0U, InGeometry.IndexFormat ) );
    return InCommandList.DrawIndexed( { .IndexCount = InGeometry.IndexCount } );
}

/* */

Lumen::FRenderAssetRegistry::FRenderAssetRegistry ( const USize InCapacity, const Bool bInRetainCpuData ) noexcept
    : Capacity( InCapacity ), bRetainCpuData( bInRetainCpuData )
{
    Assets.reserve( InCapacity );
}

/* */

Lumen::TExpected<void, Lumen::RHI::FRHIError> Lumen::FRenderAssetRegistry::Register (
    RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue, const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    LUMEN_OPTIONAL_AS(
        VertexCount, RHI::RHICheckedCast<UInt32>( InDesc.Positions.size() ),
        RHI::MakeRHIInvalidArgument( RHI::ERHIErrorCondition::Resource, "Geometry position count exceeds the UInt32 range." ) );
    LUMEN_OPTIONAL_AS(
        IndexCount, RHI::RHICheckedCast<UInt32>( InDesc.Indices.size() ),
        RHI::MakeRHIInvalidArgument( RHI::ERHIErrorCondition::Resource, "Geometry index count exceeds the UInt32 range." ) );

    if ( const TExpected<void, FRendererError> Valid = InDesc.Validate(); not Valid ) [[unlikely]]
    {
        return MakeUnexpected( RHI::MakeRHIInvalidArgument( RHI::ERHIErrorCondition::Resource, Valid.Error().Message ) );
    }

    LUMEN_OPTIONAL_AS(
        VertexBytes,
        RHI::RHICheckedMultiply( static_cast<UInt64>( VertexCount ), static_cast<UInt64>( sizeof( FRenderGeometryVertex ) ) ),
        RHI::MakeRHIInvalidArgument( RHI::ERHIErrorCondition::Resource, "Geometry byte size overflow." ) );
    LUMEN_OPTIONAL_AS( IndexBytes,
                       RHI::RHICheckedMultiply( static_cast<UInt64>( IndexCount ), static_cast<UInt64>( sizeof( UInt32 ) ) ),
                       RHI::MakeRHIInvalidArgument( RHI::ERHIErrorCondition::Resource, "Geometry byte size overflow." ) );
    LUMEN_OPTIONAL_AS( TotalBytes, RHI::RHICheckedAdd( VertexBytes, IndexBytes ),
                       RHI::MakeRHIInvalidArgument( RHI::ERHIErrorCondition::Resource, "Geometry byte size overflow." ) );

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

    LUMEN_EXPECT( Asset, CreateGeometryAsset( InDevice, InQueue, InDesc, VertexBytes, IndexBytes, VertexCount, IndexCount,
                                              bRetainCpuData ) );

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
