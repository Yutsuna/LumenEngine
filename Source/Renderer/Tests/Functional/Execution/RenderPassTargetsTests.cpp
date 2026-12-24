/**
 * @file RenderPassTargetsTests.cpp
 * @brief Checks the shared pass textures, color, depth and multisampled, and the barriers between their uses.
 */

#include <Renderer/Execution/RenderPassTargets.hpp>

#include <Device/RHIConformanceDeviceFactory.hpp>
#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHICommandStream.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <Tests/UnitTest.hpp>

#include <variant>

namespace Lumen
{

namespace
{

    constexpr RHI::FRHIExtent3D Extent{ 16U, 8U, 1U };

    [[nodiscard]] TSharedRef<RHI::IRHIDevice> MakeDevice ()
    {
        const auto Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice( false );
        LUMEN_CHECK_HAS_VALUE( Device );
        return *Device;
    }

} // namespace

LUMEN_TEST( FRenderPassTargets, ColorAttachmentIsDrawnToAndSampled )
{
    const RHI::FRHITextureDesc Desc = MakeAttachmentDesc( Extent, RHI::ERHIFormat::RGBA16Float );
    LUMEN_CHECK_TRUE( Desc.Usage == ( RHI::ERHIResourceUsage::RenderTarget | RHI::ERHIResourceUsage::ShaderResource ) );
    LUMEN_CHECK_TRUE( Desc.SampleCount == RHI::ERHISampleCount::Count1 );
    LUMEN_CHECK_TRUE( std::holds_alternative<RHI::FRHIColorClearValue>( Desc.OptimizedClear ) );

    const auto Target = FRenderPassTarget::Create( *MakeDevice(), Desc );
    LUMEN_CHECK_HAS_VALUE( Target );
    LUMEN_CHECK_TRUE( Target->Texture.HasValue() );
    LUMEN_CHECK_TRUE( Target->View.HasValue() );
    LUMEN_CHECK_TRUE( Target->State == RHI::ERHIResourceState::Common );
}

/* */

LUMEN_TEST( FRenderPassTargets, DepthAttachmentIsClearedToTheFarPlane )
{
    for ( const RHI::ERHIFormat Format : { RHI::ERHIFormat::D16Unorm, RHI::ERHIFormat::D32Float } )
    {
        const RHI::FRHITextureDesc Desc = MakeAttachmentDesc( Extent, Format );
        LUMEN_CHECK_TRUE( Desc.Usage == ( RHI::ERHIResourceUsage::DepthStencil | RHI::ERHIResourceUsage::ShaderResource ) );
        const auto *const Clear = std::get_if<RHI::FRHIDepthStencilClearValue>( &Desc.OptimizedClear );
        LUMEN_CHECK_TRUE( Clear != nullptr );
        LUMEN_CHECK_EQ( Clear->Depth, 0.0F );
        LUMEN_CHECK_HAS_VALUE( FRenderPassTarget::Create( *MakeDevice(), Desc ) );
    }
}

/* */

LUMEN_TEST( FRenderPassTargets, MultisampledAttachmentsKeepTheirSampleCount )
{
    const TSharedRef<RHI::IRHIDevice> Device = MakeDevice();
    for ( const RHI::ERHIFormat Format : { RHI::ERHIFormat::RGBA8Unorm, RHI::ERHIFormat::D32Float } )
    {
        const auto Target =
            FRenderPassTarget::Create( *Device, MakeAttachmentDesc( Extent, Format, RHI::ERHISampleCount::Count4 ) );
        LUMEN_CHECK_HAS_VALUE( Target );
        LUMEN_CHECK_TRUE( ( *Target->Texture )->GetDesc().SampleCount == RHI::ERHISampleCount::Count4 );
    }
}

/* */

LUMEN_TEST( FRenderPassTargets, TransitionsAreRecordedOnceAndOnlyWhenNeeded )
{
    const TSharedRef<RHI::IRHIDevice> Device = MakeDevice();
    const auto Allocator                     = Device->CreateCommandAllocator( RHI::ERHIQueueType::Graphics );
    LUMEN_CHECK_HAS_VALUE( Allocator );
    const auto List = Device->CreateCommandList( *Allocator );
    LUMEN_CHECK_HAS_VALUE( List );
    LUMEN_CHECK_HAS_VALUE( ( *List )->Begin() );

    auto Color = FRenderPassTarget::Create( *Device, MakeAttachmentDesc( Extent, RHI::ERHIFormat::RGBA8Unorm ) );
    auto Depth = FRenderPassTarget::Create( *Device, MakeAttachmentDesc( Extent, RHI::ERHIFormat::D32Float ) );
    LUMEN_CHECK_HAS_VALUE( Color );
    LUMEN_CHECK_HAS_VALUE( Depth );

    /** NOTE: The Null list stores one command per changed resource, whatever the number of barriers. */
    const auto RecordedCount = [&List] () noexcept -> USize
    {
        return ( *List )->GetStream().GetCommandCount();
    };
    const USize Before = RecordedCount();

    FRenderPassTransitions Transitions;
    LUMEN_CHECK_HAS_VALUE( Transitions.Record( **List ) );
    LUMEN_CHECK_EQ( RecordedCount(), Before );

    Transitions.Queue( *Color, RHI::ERHIResourceState::RenderTarget );
    Transitions.Queue( *Depth, RHI::ERHIResourceState::DepthWrite );
    LUMEN_CHECK_HAS_VALUE( Transitions.Record( **List ) );
    LUMEN_CHECK_EQ( RecordedCount(), Before + 2ULL );
    LUMEN_CHECK_TRUE( Color->State == RHI::ERHIResourceState::RenderTarget );
    LUMEN_CHECK_TRUE( Depth->State == RHI::ERHIResourceState::DepthWrite );

    /** NOTE: Both are already in these states, and nothing is left from the barrier before. */
    Transitions.Queue( *Color, RHI::ERHIResourceState::RenderTarget );
    Transitions.Queue( *Depth, RHI::ERHIResourceState::DepthWrite );
    LUMEN_CHECK_HAS_VALUE( Transitions.Record( **List ) );
    LUMEN_CHECK_EQ( RecordedCount(), Before + 2ULL );
}

/* */

LUMEN_TEST( FRenderPassTargets, UnorderedAccessesAreOrderedByABarrierEachTime )
{
    const TSharedRef<RHI::IRHIDevice> Device = MakeDevice();
    const auto Allocator                     = Device->CreateCommandAllocator( RHI::ERHIQueueType::Graphics );
    LUMEN_CHECK_HAS_VALUE( Allocator );
    const auto List = Device->CreateCommandList( *Allocator );
    LUMEN_CHECK_HAS_VALUE( List );
    LUMEN_CHECK_HAS_VALUE( ( *List )->Begin() );

    RHI::FRHITextureDesc Desc;
    Desc.Extent = Extent;
    Desc.Format = RHI::ERHIFormat::RGBA16Float;
    Desc.Usage  = RHI::ERHIResourceUsage::UnorderedAccess | RHI::ERHIResourceUsage::ShaderResource;
    auto Image  = FRenderPassTarget::Create( *Device, Desc );
    LUMEN_CHECK_HAS_VALUE( Image );

    const USize Before = ( *List )->GetStream().GetCommandCount();
    FRenderPassTransitions Transitions;
    for ( USize Access = 0ULL; Access < 2ULL; ++Access )
    {
        Transitions.Queue( *Image, RHI::ERHIResourceState::UnorderedAccess );
        LUMEN_CHECK_HAS_VALUE( Transitions.Record( **List ) );
    }
    LUMEN_CHECK_EQ( ( *List )->GetStream().GetCommandCount(), Before + 2ULL );
}

} // namespace Lumen
