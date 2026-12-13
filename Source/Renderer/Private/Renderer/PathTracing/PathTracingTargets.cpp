/**
 * @file PathTracingTargets.cpp
 * @brief Implements allocation, resize, binding sets and barrier transitions of the path tracing targets.
 */

#include <Renderer/PathTracing/PathTracingTargets.hpp>

#include <Core/EnumFlags.hpp>
#include <Maths/Scalar.hpp>
#include <RHI/Bindings/RHIBindingWrite.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Resources/RHITextureDesc.hpp>
#include <RHI/Resources/RHITextureViewDesc.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

/** @brief Writes one binding set from views given in increasing texture-unit order. */
template <Lumen::USize Count>
Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet>, Lumen::FRendererError>
CreateSampleBindingSet ( Lumen::RHI::IRHIDevice &InDevice,
                         const Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout> &InLayout,
                         const Lumen::TSharedRef<Lumen::RHI::IRHISampler> &InSampler,
                         const Lumen::TArray<Lumen::UInt32, Count> &InSlots,
                         const Lumen::TArray<Lumen::TSharedRef<Lumen::RHI::IRHITextureView>, Count> &InViews ) noexcept
{
    LUMEN_EXPECT( BindingSet, InDevice.CreateBindingSet( InLayout ) );
    Lumen::TVector<Lumen::RHI::FRHIBindingWrite> Writes;
    Writes.reserve( Count );
    for ( Lumen::USize Index = 0ULL; Index < Count; ++Index )
    {
        Writes.push_back( Lumen::RHI::FRHIBindingWrite{
            .Slot     = InSlots[Index],
            .Resource = Lumen::RHI::FRHICombinedTextureSamplerBinding{ .View = InViews[Index], .Sampler = InSampler },
        } );
    }
    LUMEN_TRY( BindingSet->Write( { Writes.data(), Writes.size() } ) );
    return BindingSet;
}

} // namespace

/**
 * Public
 */

Lumen::RHI::ERHIFormat Lumen::PathTracing::GetTargetFormat ( const EPTTarget InTarget ) noexcept
{
    /**
     * INFO: The albedo is a colour in [0, 1] and the filter targets hold demodulated lighting with its
     *       standard deviation (not its variance, whose square would overflow or underflow a half float):
     *       half floats hold both closely enough and halve the bandwidth of the wavelet passes, which read
     *       nine taps each. The short history averages a few samples of bounded radiance and serves only as
     *       a clamping reference, which half floats hold as well. The long history keeps single precision:
     *       its averages blend tiny 1 / Count weights, and the second moment is a square of the lighting.
     */
    switch ( InTarget )
    {
    case EPTTarget::Fast0:
    case EPTTarget::Fast1:
    case EPTTarget::Albedo:
    case EPTTarget::Filter0:
    case EPTTarget::Filter1:
        return RHI::ERHIFormat::RGBA16Float;
    case EPTTarget::Color0:
    case EPTTarget::Color1:
    case EPTTarget::Geometry0:
    case EPTTarget::Geometry1:
    case EPTTarget::Count:
        break;
    }
    return RHI::ERHIFormat::RGBA32Float;
}

/* */

Lumen::TExpected<Lumen::PathTracing::FPTAccumulationTargets, Lumen::FRendererError>
Lumen::PathTracing::FPTAccumulationTargets::Create ( RHI::IRHIDevice &InDevice,
                                                     const RHI::FRHIExtent3D &InOutputExtent,
                                                     const Float32 InRenderScale,
                                                     FPTTargetLayouts InLayouts ) noexcept
{
    const RHI::FRHIExtent3D Internal = ComputeInternalExtent( InOutputExtent, InRenderScale );
    LUMEN_EXPECT( Allocated, Allocate( InDevice, Internal, InLayouts ) );

    FPTAccumulationTargets Targets( std::move( InLayouts ), InRenderScale, Internal );
    Targets.Storage = std::move( Allocated );
    return Targets;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTAccumulationTargets::Resize (
    RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InOutputExtent, Bool &OutbResized ) noexcept
{
    OutbResized                         = false;
    const RHI::FRHIExtent3D NewInternal = ComputeInternalExtent( InOutputExtent, RenderScale );
    if ( NewInternal == InternalExtent )
    {
        return {};
    }

    LUMEN_EXPECT( Replacement, Allocate( InDevice, NewInternal, Layouts ) );
    Storage        = std::move( Replacement );
    InternalExtent = NewInternal;
    OutbResized    = true;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTAccumulationTargets::TransitionTo (
    RHI::IRHICommandList &InCommandList, const EPTTarget InTarget, const RHI::ERHIResourceState InAfter ) noexcept
{
    FTargetTexture &Target = Storage.Textures[static_cast<USize>( InTarget )];
    if ( Target.State == InAfter )
    {
        return {};
    }

    const RHI::FRHITransition Transition = RHI::FRHITextureTransition{
        .Texture          = *Target.Texture,
        .Range            = RHI::FRHISubresourceRange{},
        .Before           = Target.State,
        .After            = InAfter,
        .SourceQueue      = RHI::ERHIQueueType::Graphics,
        .DestinationQueue = RHI::ERHIQueueType::Graphics,
    };
    LUMEN_TRY( InCommandList.Transition( { &Transition, 1ULL } ) );
    Target.State = InAfter;
    return {};
}

/**
 * Private
 */

Lumen::PathTracing::FPTAccumulationTargets::FPTAccumulationTargets ( FPTTargetLayouts InLayouts,
                                                                     const Float32 InRenderScale,
                                                                     const RHI::FRHIExtent3D &InInternalExtent ) noexcept
    : Layouts( std::move( InLayouts ) ), RenderScale( InRenderScale ), InternalExtent( InInternalExtent )
{
    /* */
}

/* */

Lumen::RHI::FRHIExtent3D
Lumen::PathTracing::FPTAccumulationTargets::ComputeInternalExtent ( const RHI::FRHIExtent3D &InOutputExtent,
                                                                    const Float32 InRenderScale ) noexcept
{
    const UInt32 Width  = Maths::Max( 1U, static_cast<UInt32>( static_cast<Float32>( InOutputExtent.Width ) * InRenderScale ) );
    const UInt32 Height = Maths::Max( 1U, static_cast<UInt32>( static_cast<Float32>( InOutputExtent.Height ) * InRenderScale ) );
    return { Width, Height, 1U };
}

/* */

Lumen::TExpected<Lumen::PathTracing::FPTAccumulationTargets::FTargetStorage, Lumen::FRendererError>
Lumen::PathTracing::FPTAccumulationTargets::Allocate ( RHI::IRHIDevice &InDevice,
                                                       const RHI::FRHIExtent3D &InInternalExtent,
                                                       const FPTTargetLayouts &InLayouts ) noexcept
{
    FTargetStorage Allocated{};
    for ( USize Index = 0ULL; Index < PTTargetCount; ++Index )
    {
        const RHI::FRHITextureDesc TextureDesc{
            .Extent         = InInternalExtent,
            .Format         = GetTargetFormat( static_cast<EPTTarget>( Index ) ),
            .Usage          = RHI::ERHIResourceUsage::RenderTarget | RHI::ERHIResourceUsage::ShaderResource,
            .InitialState   = RHI::ERHIResourceState::Common,
            .OptimizedClear = RHI::FRHIColorClearValue{},
        };
        LUMEN_EXPECT( Texture, InDevice.CreateTexture( TextureDesc ) );

        RHI::FRHITextureViewDesc ViewDesc;
        ViewDesc.Texture = Texture;
        LUMEN_EXPECT( View, InDevice.CreateTextureView( ViewDesc ) );

        Allocated.Textures[Index].Texture.Emplace( std::move( Texture ) );
        Allocated.Textures[Index].View.Emplace( std::move( View ) );
        Allocated.Textures[Index].State = RHI::ERHIResourceState::Common;
    }

    const auto ViewOf = [&Allocated] ( const EPTTarget InTarget ) noexcept -> const TSharedRef<RHI::IRHITextureView> &
    {
        return *Allocated.Textures[static_cast<USize>( InTarget )].View;
    };

    for ( UInt32 HistoryIndex = 0U; HistoryIndex < 2U; ++HistoryIndex )
    {
        const TSharedRef<RHI::IRHITextureView> &Color    = ViewOf( PingPongTarget( EPTTarget::Color0, HistoryIndex ) );
        const TSharedRef<RHI::IRHITextureView> &Geometry = ViewOf( PingPongTarget( EPTTarget::Geometry0, HistoryIndex ) );
        const TSharedRef<RHI::IRHITextureView> &Fast     = ViewOf( PingPongTarget( EPTTarget::Fast0, HistoryIndex ) );
        const TSharedRef<RHI::IRHITextureView> &Albedo   = ViewOf( EPTTarget::Albedo );

        LUMEN_EXPECT( HistorySet, CreateSampleBindingSet<FRenderPathTracingShaderSet::AccumulateTextureCount>(
                                      InDevice, InLayouts.HistoryLayout, InLayouts.Sampler, InLayouts.HistorySlots,
                                      { Color, Geometry, Fast } ) );
        Allocated.BindingSets[HistoryIndex].Emplace( std::move( HistorySet ) );

        LUMEN_EXPECT( AccumulatedSet,
                      CreateSampleBindingSet<FRenderPathTracingShaderSet::ResolveTextureCount>(
                          InDevice, InLayouts.PostLayout, InLayouts.Sampler, InLayouts.PostSlots, { Color, Geometry, Albedo } ) );
        Allocated.BindingSets[2ULL + HistoryIndex].Emplace( std::move( AccumulatedSet ) );

        for ( UInt32 FilterIndex = 0U; FilterIndex < 2U; ++FilterIndex )
        {
            const TSharedRef<RHI::IRHITextureView> &Filter = ViewOf( PingPongTarget( EPTTarget::Filter0, FilterIndex ) );
            LUMEN_EXPECT( FilteredSet, CreateSampleBindingSet<FRenderPathTracingShaderSet::ResolveTextureCount>(
                                           InDevice, InLayouts.PostLayout, InLayouts.Sampler, InLayouts.PostSlots,
                                           { Filter, Geometry, Albedo } ) );
            Allocated.BindingSets[4ULL + 2ULL * FilterIndex + HistoryIndex].Emplace( std::move( FilteredSet ) );
        }
    }
    return Allocated;
}
