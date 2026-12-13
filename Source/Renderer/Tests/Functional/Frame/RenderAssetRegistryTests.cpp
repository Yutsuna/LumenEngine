/**
 * @file RenderAssetRegistryTests.cpp
 * @brief Functional coverage for control-time geometry asset registration on Null RHI.
 */

#include <Renderer/Frame/RenderAssetRegistry.hpp>

#include <Device/RHIConformanceDeviceFactory.hpp>

#include <Maths/Vec.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <RHI/Resources/RHIResourceUsage.hpp>
#include <Templates/Array.hpp>
#include <Tests/UnitTest.hpp>

#include <limits>

namespace Lumen
{

namespace
{

    /** @brief Creates the deterministic Null device used by these functional tests. */
    [[nodiscard]] TExpected<TSharedRef<RHI::IRHIDevice>, RHI::FRHIError> MakeTestDevice () noexcept
    {
        RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
        Factory.SetDefaultValidation( false );
        return Factory.CreateDevice();
    }

    /** @brief Requests the always-present graphics queue. */
    [[nodiscard]] TExpected<TSharedRef<RHI::IRHIQueue>, RHI::FRHIError> MakeTestQueue ( RHI::IRHIDevice &InDevice ) noexcept
    {
        return InDevice.GetQueue( RHI::ERHIQueueType::Graphics, 0U );
    }

    /** @brief A three-vertex triangle with one triangle's worth of indices. */
    [[nodiscard]] TArray<Maths::FVec3f, 3> MakeTrianglePositions () noexcept
    {
        return { Maths::FVec3f{ 0.0F, 0.0F, 0.0F }, Maths::FVec3f{ 1.0F, 0.0F, 0.0F }, Maths::FVec3f{ 0.0F, 1.0F, 0.0F } };
    }

    /** @brief A four-vertex quad with two triangles' worth of indices. */
    [[nodiscard]] TArray<Maths::FVec3f, 4> MakeQuadPositions () noexcept
    {
        return { Maths::FVec3f{ 0.0F, 0.0F, 0.0F }, Maths::FVec3f{ 1.0F, 0.0F, 0.0F }, Maths::FVec3f{ 1.0F, 1.0F, 0.0F },
                 Maths::FVec3f{ 0.0F, 1.0F, 0.0F } };
    }

    /** @brief Builds a descriptor over borrowed arrays that outlive the Register call. */
    template <typename PositionArray, typename IndexArray>
    [[nodiscard]] FRenderGeometryAssetDesc
    MakeDesc ( const UInt64 InId, const PositionArray &InPositions, const IndexArray &InIndices ) noexcept
    {
        return FRenderGeometryAssetDesc{ .Id        = FRenderGeometryId( InId ),
                                         .Positions = TSpan<const Maths::FVec3f>( InPositions.data(), InPositions.size() ),
                                         .Indices   = TSpan<const UInt32>( InIndices.data(), InIndices.size() ) };
    }

    /** @brief True when InUsage contains every bit of InRequired. */
    [[nodiscard]] Bool HasAllUsage ( const RHI::ERHIResourceUsage InUsage, const RHI::ERHIResourceUsage InRequired ) noexcept
    {
        return ( InUsage & InRequired ) == InRequired;
    }

} // namespace

LUMEN_TEST( FRenderAssetRegistry, RegistersTriangleAndQuadWithExpectedBuffers )
{
    const auto Device = MakeTestDevice();
    LUMEN_CHECK_HAS_VALUE( Device );
    if ( not Device )
    {
        return;
    }
    const auto Queue = MakeTestQueue( **Device );
    LUMEN_CHECK_HAS_VALUE( Queue );
    if ( not Queue )
    {
        return;
    }

    FRenderAssetRegistry Registry( 4ULL );
    const TArray<Maths::FVec3f, 3> TrianglePositions = MakeTrianglePositions();
    const TArray<UInt32, 3> TriangleIndices{ 0U, 1U, 2U };
    const TArray<Maths::FVec3f, 4> QuadPositions = MakeQuadPositions();
    const TArray<UInt32, 6> QuadIndices{ 0U, 1U, 2U, 0U, 2U, 3U };

    const TArray<Maths::FVec3f, 3> TriangleColors{ Maths::FVec3f{ 1.0F, 0.0F, 0.0F }, Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
                                                   Maths::FVec3f{ 0.0F, 0.0F, 1.0F } };
    const FRenderGeometryAssetDesc TriangleDesc{
        .Id        = FRenderGeometryId( 1ULL ),
        .Positions = TSpan<const Maths::FVec3f>( TrianglePositions.data(), TrianglePositions.size() ),
        .Colors    = TSpan<const Maths::FVec3f>( TriangleColors.data(), TriangleColors.size() ),
        .Indices   = TSpan<const UInt32>( TriangleIndices.data(), TriangleIndices.size() ) };
    LUMEN_CHECK_HAS_VALUE( Registry.Register( **Device, **Queue, TriangleDesc ) );
    LUMEN_CHECK_HAS_VALUE( Registry.Register( **Device, **Queue, MakeDesc( 2ULL, QuadPositions, QuadIndices ) ) );
    LUMEN_CHECK_EQ( Registry.GetSize(), 2ULL );
    LUMEN_CHECK_EQ( Registry.GetCapacity(), 4ULL );
    LUMEN_CHECK_EQ( Registry.GetAssets().size(), 2ULL );

    const FRenderGeometryAsset &Triangle = Registry.GetAssets()[0];
    const FRenderGeometryAsset &Quad     = Registry.GetAssets()[1];
    LUMEN_CHECK_EQ( Triangle.Id, FRenderGeometryId( 1ULL ) );
    LUMEN_CHECK_EQ( Quad.Id, FRenderGeometryId( 2ULL ) );
    LUMEN_CHECK_EQ( Triangle.VertexCount, 3U );
    LUMEN_CHECK_EQ( Triangle.IndexCount, 3U );
    LUMEN_CHECK_EQ( Quad.VertexCount, 4U );
    LUMEN_CHECK_EQ( Quad.IndexCount, 6U );
    LUMEN_CHECK( Triangle.IndexFormat == RHI::ERHIIndexFormat::Index32 );
    LUMEN_CHECK( Quad.IndexFormat == RHI::ERHIIndexFormat::Index32 );

    const RHI::FRHIBufferDesc &TriangleVertexDesc = Triangle.VertexBuffer->GetDesc();
    const RHI::FRHIBufferDesc &TriangleIndexDesc  = Triangle.IndexBuffer->GetDesc();
    LUMEN_CHECK_EQ( TriangleVertexDesc.Size, static_cast<UInt64>( 3ULL * sizeof( FRenderGeometryVertex ) ) );
    LUMEN_CHECK_EQ( TriangleIndexDesc.Size, static_cast<UInt64>( 3ULL * sizeof( UInt32 ) ) );
    LUMEN_CHECK_TRUE( HasAllUsage( TriangleVertexDesc.Usage, RHI::ERHIResourceUsage::VertexBuffer |
                                                                 RHI::ERHIResourceUsage::CopySource |
                                                                 RHI::ERHIResourceUsage::CopyDestination ) );
    LUMEN_CHECK_TRUE( HasAllUsage( TriangleIndexDesc.Usage, RHI::ERHIResourceUsage::IndexBuffer |
                                                                RHI::ERHIResourceUsage::CopySource |
                                                                RHI::ERHIResourceUsage::CopyDestination ) );
    LUMEN_CHECK( TriangleVertexDesc.MemoryClass == RHI::ERHIMemoryClass::DeviceLocal );
    LUMEN_CHECK( TriangleIndexDesc.MemoryClass == RHI::ERHIMemoryClass::DeviceLocal );
    LUMEN_CHECK_EQ( Quad.VertexBuffer->GetDesc().Size, static_cast<UInt64>( 4ULL * sizeof( FRenderGeometryVertex ) ) );
    LUMEN_CHECK_EQ( Quad.IndexBuffer->GetDesc().Size, static_cast<UInt64>( 6ULL * sizeof( UInt32 ) ) );
    LUMEN_CHECK_TRUE( Triangle.Normals.empty() );
    LUMEN_CHECK_TRUE( Quad.Normals.empty() );

    LUMEN_CHECK( Registry.Find( FRenderGeometryId( 1ULL ) ) == &Triangle );
    LUMEN_CHECK( Registry.Find( FRenderGeometryId( 2ULL ) ) == &Quad );
    LUMEN_CHECK( Registry.Find( FRenderGeometryId( 99ULL ) ) == nullptr );
}

LUMEN_TEST( FRenderAssetRegistry, RetainsAuthoredNormalsCpuSideWithoutChangingVertexLayout )
{
    const auto Device = MakeTestDevice();
    LUMEN_CHECK_HAS_VALUE( Device );
    if ( not Device )
    {
        return;
    }
    const auto Queue = MakeTestQueue( **Device );
    LUMEN_CHECK_HAS_VALUE( Queue );
    if ( not Queue )
    {
        return;
    }

    const TArray<Maths::FVec3f, 3> Positions = MakeTrianglePositions();
    const TArray<UInt32, 3> Indices{ 0U, 1U, 2U };
    const TArray<Maths::FVec3f, 3> Normals{ Maths::FVec3f{ 0.0F, 1.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, 1.0F },
                                            Maths::FVec3f{ 1.0F, 0.0F, 0.0F } };
    const FRenderGeometryAssetDesc Desc{
        .Id        = FRenderGeometryId( 11ULL ),
        .Positions = TSpan<const Maths::FVec3f>( Positions.data(), Positions.size() ),
        .Normals   = TSpan<const Maths::FVec3f>( Normals.data(), Normals.size() ),
        .Indices   = TSpan<const UInt32>( Indices.data(), Indices.size() ),
    };

    /**
     * INFO: Raster registries retain no CPU geometry copy; path tracing registries retain
     *       positions/normals/indices so the PT pass can flatten the scene.
     */

    FRenderAssetRegistry RasterRegistry( 1ULL );
    LUMEN_CHECK_HAS_VALUE( RasterRegistry.Register( **Device, **Queue, Desc ) );
    const FRenderGeometryAsset *RasterAsset = RasterRegistry.Find( FRenderGeometryId( 11ULL ) );
    LUMEN_CHECK( RasterAsset != nullptr );
    if ( RasterAsset == nullptr )
    {
        return;
    }
    LUMEN_CHECK_TRUE( RasterAsset->Positions.empty() );
    LUMEN_CHECK_TRUE( RasterAsset->Normals.empty() );
    LUMEN_CHECK_TRUE( RasterAsset->Indices.empty() );

    FRenderAssetRegistry PathTracingRegistry( 1ULL, true );
    LUMEN_CHECK_HAS_VALUE( PathTracingRegistry.Register( **Device, **Queue, Desc ) );
    const FRenderGeometryAsset *Asset = PathTracingRegistry.Find( FRenderGeometryId( 11ULL ) );
    LUMEN_CHECK( Asset != nullptr );
    if ( Asset == nullptr )
    {
        return;
    }

    LUMEN_CHECK_EQ( Asset->Positions.size(), 3ULL );
    LUMEN_CHECK_TRUE( Asset->Positions[0] == Positions[0] );
    LUMEN_CHECK_EQ( Asset->Normals.size(), 3ULL );
    LUMEN_CHECK_TRUE( Asset->Normals[0] == Normals[0] );
    LUMEN_CHECK_TRUE( Asset->Normals[1] == Normals[1] );
    LUMEN_CHECK_TRUE( Asset->Normals[2] == Normals[2] );
    LUMEN_CHECK_EQ( Asset->Indices.size(), 3ULL );
    LUMEN_CHECK_EQ( Asset->VertexBuffer->GetDesc().Size, static_cast<UInt64>( 3ULL * sizeof( FRenderGeometryVertex ) ) );
}

LUMEN_TEST( FRenderAssetRegistry, RejectsDuplicateAndMalformedDescriptors )
{
    const auto Device = MakeTestDevice();
    LUMEN_CHECK_HAS_VALUE( Device );
    if ( not Device )
    {
        return;
    }
    const auto Queue = MakeTestQueue( **Device );
    LUMEN_CHECK_HAS_VALUE( Queue );
    if ( not Queue )
    {
        return;
    }

    FRenderAssetRegistry Registry( 8ULL );
    const TArray<Maths::FVec3f, 3> Positions = MakeTrianglePositions();
    const TArray<UInt32, 3> Indices{ 0U, 1U, 2U };
    LUMEN_CHECK_HAS_VALUE( Registry.Register( **Device, **Queue, MakeDesc( 5ULL, Positions, Indices ) ) );
    const FRenderGeometryAsset *Original = Registry.Find( FRenderGeometryId( 5ULL ) );

    const TArray<Maths::FVec3f, 4> QuadPositions = MakeQuadPositions();
    const TArray<UInt32, 6> QuadIndices{ 0U, 1U, 2U, 0U, 2U, 3U };
    const auto Duplicate = Registry.Register( **Device, **Queue, MakeDesc( 5ULL, QuadPositions, QuadIndices ) );
    LUMEN_CHECK_HAS_ERROR( Duplicate );
    LUMEN_CHECK( Duplicate.Error().Code == RHI::ERHIErrorCode::InvalidArgument );
    LUMEN_CHECK_EQ( Registry.GetSize(), 1ULL );
    LUMEN_CHECK( Registry.Find( FRenderGeometryId( 5ULL ) ) == Original );
    LUMEN_CHECK_EQ( Original->VertexCount, 3U );

    const TArray<Maths::FVec3f, 2> TooFewPositions{ Maths::FVec3f{ 0.0F }, Maths::FVec3f{ 1.0F } };
    const TArray<UInt32, 3> TriangleIndices{ 0U, 1U, 2U };
    LUMEN_CHECK( Registry.Register( **Device, **Queue, MakeDesc( 0ULL, Positions, TriangleIndices ) ).Error().Code ==
                 RHI::ERHIErrorCode::InvalidArgument );
    LUMEN_CHECK( Registry.Register( **Device, **Queue, MakeDesc( 6ULL, TooFewPositions, TriangleIndices ) ).Error().Code ==
                 RHI::ERHIErrorCode::InvalidArgument );

    const TArray<UInt32, 2> TooFewIndices{ 0U, 1U };
    LUMEN_CHECK( Registry.Register( **Device, **Queue, MakeDesc( 7ULL, Positions, TooFewIndices ) ).Error().Code ==
                 RHI::ERHIErrorCode::InvalidArgument );

    const TArray<UInt32, 4> NotMultipleOfThree{ 0U, 1U, 2U, 0U };
    LUMEN_CHECK( Registry.Register( **Device, **Queue, MakeDesc( 8ULL, QuadPositions, NotMultipleOfThree ) ).Error().Code ==
                 RHI::ERHIErrorCode::InvalidArgument );

    const TArray<UInt32, 3> OutOfRangeIndices{ 0U, 1U, 3U };
    LUMEN_CHECK( Registry.Register( **Device, **Queue, MakeDesc( 9ULL, Positions, OutOfRangeIndices ) ).Error().Code ==
                 RHI::ERHIErrorCode::InvalidArgument );

    const TArray<Maths::FVec3f, 2> MismatchedColors{ Maths::FVec3f{ 1.0F }, Maths::FVec3f{ 1.0F } };
    const FRenderGeometryAssetDesc MismatchedDesc{
        .Id        = FRenderGeometryId( 10ULL ),
        .Positions = TSpan<const Maths::FVec3f>( Positions.data(), Positions.size() ),
        .Colors    = TSpan<const Maths::FVec3f>( MismatchedColors.data(), MismatchedColors.size() ),
        .Indices   = TSpan<const UInt32>( TriangleIndices.data(), TriangleIndices.size() ),
    };
    LUMEN_CHECK( Registry.Register( **Device, **Queue, MismatchedDesc ).Error().Code == RHI::ERHIErrorCode::InvalidArgument );
    LUMEN_CHECK_EQ( Registry.GetSize(), 1ULL );
    LUMEN_CHECK( Registry.Find( FRenderGeometryId( 9ULL ) ) == nullptr );
}

LUMEN_TEST( FRenderAssetRegistry, CapacityOverflowAndZeroCapacityRejectBeforeCreation )
{
    const auto Device = MakeTestDevice();
    LUMEN_CHECK_HAS_VALUE( Device );
    if ( not Device )
    {
        return;
    }
    const auto Queue = MakeTestQueue( **Device );
    LUMEN_CHECK_HAS_VALUE( Queue );
    if ( not Queue )
    {
        return;
    }

    const TArray<Maths::FVec3f, 3> Positions = MakeTrianglePositions();
    const TArray<UInt32, 3> Indices{ 0U, 1U, 2U };
    FRenderAssetRegistry Full( 1ULL );
    LUMEN_CHECK_HAS_VALUE( Full.Register( **Device, **Queue, MakeDesc( 1ULL, Positions, Indices ) ) );
    const auto Overflow = Full.Register( **Device, **Queue, MakeDesc( 2ULL, Positions, Indices ) );
    LUMEN_CHECK_HAS_ERROR( Overflow );
    LUMEN_CHECK( Overflow.Error().Code == RHI::ERHIErrorCode::OutOfMemory );
    LUMEN_CHECK_EQ( Full.GetSize(), 1ULL );
    LUMEN_CHECK( Full.Find( FRenderGeometryId( 2ULL ) ) == nullptr );

    FRenderAssetRegistry Empty( 0ULL );
    const auto Rejected = Empty.Register( **Device, **Queue, MakeDesc( 1ULL, Positions, Indices ) );
    LUMEN_CHECK_HAS_ERROR( Rejected );
    LUMEN_CHECK( Rejected.Error().Code == RHI::ERHIErrorCode::OutOfMemory );
    LUMEN_CHECK_EQ( Empty.GetSize(), 0ULL );
    LUMEN_CHECK_EQ( Empty.GetCapacity(), 0ULL );
}

LUMEN_TEST( FRenderAssetRegistry, GetAssetsUsesCanonicalIdOrder )
{
    const auto Device = MakeTestDevice();
    LUMEN_CHECK_HAS_VALUE( Device );
    if ( not Device )
    {
        return;
    }
    const auto Queue = MakeTestQueue( **Device );
    LUMEN_CHECK_HAS_VALUE( Queue );
    if ( not Queue )
    {
        return;
    }

    const TArray<Maths::FVec3f, 3> Positions = MakeTrianglePositions();
    const TArray<UInt32, 3> Indices{ 0U, 1U, 2U };
    FRenderAssetRegistry Registry( 3ULL );
    LUMEN_CHECK_HAS_VALUE( Registry.Register( **Device, **Queue, MakeDesc( 20ULL, Positions, Indices ) ) );
    LUMEN_CHECK_HAS_VALUE( Registry.Register( **Device, **Queue, MakeDesc( 5ULL, Positions, Indices ) ) );
    LUMEN_CHECK_HAS_VALUE( Registry.Register( **Device, **Queue, MakeDesc( 12ULL, Positions, Indices ) ) );

    LUMEN_CHECK_EQ( Registry.GetSize(), 3ULL );
    LUMEN_CHECK_EQ( Registry.GetAssets()[0].Id, FRenderGeometryId( 5ULL ) );
    LUMEN_CHECK_EQ( Registry.GetAssets()[1].Id, FRenderGeometryId( 12ULL ) );
    LUMEN_CHECK_EQ( Registry.GetAssets()[2].Id, FRenderGeometryId( 20ULL ) );
}

LUMEN_TEST( ValidateRenderGeometry, AcceptsTrianglesAndRejectsMalformedSpans )
{
    /**
     * INFO: The shared span core is the first validation barrier (provider side): nonempty
     *       triangles, matching optional colors and in-range indices pass; every malformed
     *       shape fails with InvalidDesc before any copy or id allocation happens.
     */

    const TArray<Maths::FVec3f, 3> Positions = MakeTrianglePositions();
    const TArray<UInt32, 3> Indices{ 0U, 1U, 2U };
    const TArray<Maths::FVec3f, 3> Colors{ Maths::FVec3f{ 1.0F }, Maths::FVec3f{ 1.0F }, Maths::FVec3f{ 1.0F } };
    const TArray<Maths::FVec3f, 2> ShortColors{ Maths::FVec3f{ 1.0F }, Maths::FVec3f{ 1.0F } };
    const TArray<Maths::FVec3f, 3> Normals{ Maths::FVec3f{ 0.0F, 0.0F, 1.0F }, Maths::FVec3f{ 0.0F, 0.0F, 1.0F },
                                            Maths::FVec3f{ 0.0F, 0.0F, 1.0F } };
    const TArray<Maths::FVec3f, 3> ShortNormals{ Maths::FVec3f{ 0.0F, 0.0F, 1.0F }, Maths::FVec3f{ 0.0F, 0.0F, 1.0F } };
    const TArray<Maths::FVec3f, 3> ZeroNormals{ Maths::FVec3f{ 0.0F }, Maths::FVec3f{ 0.0F }, Maths::FVec3f{ 0.0F } };
    const TArray<Maths::FVec3f, 3> TinyNormals{ Maths::FVec3f{ 0.0F, 0.0F, 1.0e-7F }, Maths::FVec3f{ 0.0F, 0.0F, 1.0e-7F },
                                                Maths::FVec3f{ 0.0F, 0.0F, 1.0e-7F } };
    const TArray<Maths::FVec3f, 3> NanNormals{ Maths::FVec3f{ std::numeric_limits<Float32>::quiet_NaN() },
                                               Maths::FVec3f{ 0.0F, 0.0F, 1.0F }, Maths::FVec3f{ 0.0F, 0.0F, 1.0F } };
    const TArray<Maths::FVec3f, 3> InfiniteNormals{ Maths::FVec3f{ std::numeric_limits<Float32>::infinity() },
                                                    Maths::FVec3f{ 0.0F, 0.0F, 1.0F }, Maths::FVec3f{ 0.0F, 0.0F, 1.0F } };
    const TArray<UInt32, 4> PartialIndices{ 0U, 1U, 2U, 0U };
    const TArray<UInt32, 3> DanglingIndices{ 0U, 1U, 3U };

    const TSpan<const Maths::FVec3f> PositionSpan( Positions.data(), Positions.size() );
    const TSpan<const Maths::FVec3f> ColorSpan( Colors.data(), Colors.size() );
    const TSpan<const Maths::FVec3f> ShortColorSpan( ShortColors.data(), ShortColors.size() );
    const TSpan<const Maths::FVec3f> NormalSpan( Normals.data(), Normals.size() );
    const TSpan<const Maths::FVec3f> ShortNormalSpan( ShortNormals.data(), ShortNormals.size() );
    const TSpan<const Maths::FVec3f> ZeroNormalSpan( ZeroNormals.data(), ZeroNormals.size() );
    const TSpan<const Maths::FVec3f> TinyNormalSpan( TinyNormals.data(), TinyNormals.size() );
    const TSpan<const Maths::FVec3f> NanNormalSpan( NanNormals.data(), NanNormals.size() );
    const TSpan<const Maths::FVec3f> InfiniteNormalSpan( InfiniteNormals.data(), InfiniteNormals.size() );
    const TSpan<const UInt32> IndexSpan( Indices.data(), Indices.size() );
    const TSpan<const UInt32> PartialIndexSpan( PartialIndices.data(), PartialIndices.size() );
    const TSpan<const UInt32> DanglingIndexSpan( DanglingIndices.data(), DanglingIndices.size() );

    LUMEN_CHECK_HAS_VALUE( ValidateRenderGeometry( { .Positions = PositionSpan, .Indices = IndexSpan } ) );
    LUMEN_CHECK_HAS_VALUE( ValidateRenderGeometry( { .Positions = PositionSpan, .Colors = ColorSpan, .Indices = IndexSpan } ) );
    LUMEN_CHECK_HAS_VALUE( ValidateRenderGeometry( { .Positions = PositionSpan, .Normals = NormalSpan, .Indices = IndexSpan } ) );
    LUMEN_CHECK_HAS_ERROR(
        ValidateRenderGeometry( { .Positions = PositionSpan, .Colors = ShortColorSpan, .Indices = IndexSpan } ) );
    LUMEN_CHECK_HAS_ERROR(
        ValidateRenderGeometry( { .Positions = PositionSpan, .Normals = ShortNormalSpan, .Indices = IndexSpan } ) );
    LUMEN_CHECK_HAS_ERROR(
        ValidateRenderGeometry( { .Positions = PositionSpan, .Normals = ZeroNormalSpan, .Indices = IndexSpan } ) );
    LUMEN_CHECK_HAS_ERROR(
        ValidateRenderGeometry( { .Positions = PositionSpan, .Normals = TinyNormalSpan, .Indices = IndexSpan } ) );
    LUMEN_CHECK_HAS_ERROR(
        ValidateRenderGeometry( { .Positions = PositionSpan, .Normals = NanNormalSpan, .Indices = IndexSpan } ) );
    LUMEN_CHECK_HAS_ERROR(
        ValidateRenderGeometry( { .Positions = PositionSpan, .Normals = InfiniteNormalSpan, .Indices = IndexSpan } ) );
    LUMEN_CHECK_HAS_ERROR( ValidateRenderGeometry( { .Positions = PositionSpan, .Indices = PartialIndexSpan } ) );
    LUMEN_CHECK_HAS_ERROR( ValidateRenderGeometry( { .Positions = PositionSpan, .Indices = DanglingIndexSpan } ) );
    LUMEN_CHECK_HAS_ERROR( ValidateRenderGeometry( { .Positions = {}, .Indices = IndexSpan } ) );
    LUMEN_CHECK_TRUE( ValidateRenderGeometry( { .Positions = PositionSpan, .Indices = DanglingIndexSpan } ).Error() ==
                      ERenderAssetError::InvalidDesc );
}

LUMEN_TEST( FSurfaceDesc, ValidateChecksFinitenessRangesAndMetallicPrecedence )
{
    LUMEN_CHECK_HAS_VALUE( FSurfaceDesc{}.Validate() );
    LUMEN_CHECK_FALSE( FSurfaceDesc{}.IsRefractive() );

    FSurfaceDesc Refractive;
    Refractive.Transmission = 1.0F;
    LUMEN_CHECK_HAS_VALUE( Refractive.Validate() );
    LUMEN_CHECK_TRUE( Refractive.IsRefractive() );

    /**
     * INFO: Both non-zero is legal data; Metallic wins. The shader reads the same rule through the
     *       packed surface, so the precedence is pinned here without needing a device.
     */

    Refractive.Metallic = 1.0F;
    LUMEN_CHECK_HAS_VALUE( Refractive.Validate() );
    LUMEN_CHECK_FALSE( Refractive.IsRefractive() );

    FSurfaceDesc OverMetallic;
    OverMetallic.Metallic = 1.5F;
    LUMEN_CHECK_HAS_ERROR( OverMetallic.Validate() );

    FSurfaceDesc NegativeRoughness;
    NegativeRoughness.Roughness = -0.1F;
    LUMEN_CHECK_HAS_ERROR( NegativeRoughness.Validate() );

    FSurfaceDesc NanTransmission;
    NanTransmission.Transmission = std::numeric_limits<Float32>::quiet_NaN();
    LUMEN_CHECK_HAS_ERROR( NanTransmission.Validate() );

    FSurfaceDesc InfiniteClearcoat;
    InfiniteClearcoat.Clearcoat = std::numeric_limits<Float32>::infinity();
    LUMEN_CHECK_HAS_ERROR( InfiniteClearcoat.Validate() );

    FSurfaceDesc TooLowIor;
    TooLowIor.IOR = 0.5F;
    LUMEN_CHECK_HAS_ERROR( TooLowIor.Validate() );
    LUMEN_CHECK( TooLowIor.Validate().Error().Message.find( "IOR" ) != FString::npos );

    FSurfaceDesc NegativeEmission;
    NegativeEmission.EmissionStrength = -1.0F;
    LUMEN_CHECK_HAS_ERROR( NegativeEmission.Validate() );

    FSurfaceDesc NanBaseColor;
    NanBaseColor.BaseColor.Y = std::numeric_limits<Float32>::quiet_NaN();
    LUMEN_CHECK_HAS_ERROR( NanBaseColor.Validate() );
}

LUMEN_TEST( FRenderAssetRegistry, UnregisterRemovesOnlyTheNamedAsset )
{
    const auto Device = MakeTestDevice();
    LUMEN_CHECK_HAS_VALUE( Device );
    if ( not Device )
    {
        return;
    }
    const auto Queue = MakeTestQueue( **Device );
    LUMEN_CHECK_HAS_VALUE( Queue );
    if ( not Queue )
    {
        return;
    }

    const TArray<Maths::FVec3f, 3> Positions = MakeTrianglePositions();
    const TArray<UInt32, 3> Indices{ 0U, 1U, 2U };
    FRenderAssetRegistry Registry( 2ULL );
    LUMEN_CHECK_HAS_VALUE( Registry.Register( **Device, **Queue, MakeDesc( 1ULL, Positions, Indices ) ) );
    LUMEN_CHECK_HAS_VALUE( Registry.Register( **Device, **Queue, MakeDesc( 2ULL, Positions, Indices ) ) );

    LUMEN_CHECK_TRUE( Registry.Unregister( FRenderGeometryId( 1ULL ) ) );
    LUMEN_CHECK_FALSE( Registry.Unregister( FRenderGeometryId( 1ULL ) ) );
    LUMEN_CHECK_FALSE( Registry.Unregister( FRenderGeometryId( 99ULL ) ) );
    LUMEN_CHECK_EQ( Registry.GetSize(), 1ULL );
    LUMEN_CHECK( Registry.Find( FRenderGeometryId( 1ULL ) ) == nullptr );
    LUMEN_CHECK( Registry.Find( FRenderGeometryId( 2ULL ) ) != nullptr );
}

} // namespace Lumen
