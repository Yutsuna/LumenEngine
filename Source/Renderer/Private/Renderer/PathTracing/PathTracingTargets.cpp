/**
 * @file PathTracingTargets.cpp
 * @brief Implements allocation, resize, binding sets and barriers of the path tracing textures.
 */

#include <Renderer/PathTracing/PathTracingTargets.hpp>

#include <Core/EnumFlags.hpp>
#include <Maths/Scalar.hpp>
#include <RHI/Bindings/RHIBindingWrite.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Resources/RHITextureDesc.hpp>
#include <RHI/Resources/RHITextureViewDesc.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

using Lumen::PathTracing::EPTTarget;

/** Copies of each slot the history holds: one is read while the other is written. */
constexpr Lumen::UInt32 HistoryCopyCount = 2U;

/**
 * @struct FSetTargets
 * @brief The targets that differ from one binding set to the next.
 */
struct FSetTargets
{
    EPTTarget Lighting; /**< Sampled lighting: of the previous image, or the input of a wavelet pass. */
    EPTTarget PreviousGuide;
    EPTTarget NextGuide;
    EPTTarget Output;
};

/** The binding sets, in EPTBindingSet order. A kernel that reads no guide is given the ones of the first image. */
constexpr Lumen::TArray<FSetTargets, Lumen::PathTracing::PTBindingSetCount> SetTargets = { {
    { EPTTarget::Lighting0, EPTTarget::Guide0, EPTTarget::Guide1, EPTTarget::FilterInput },
    { EPTTarget::Lighting1, EPTTarget::Guide1, EPTTarget::Guide0, EPTTarget::FilterInput },
    { EPTTarget::Lighting0, EPTTarget::Guide0, EPTTarget::Guide1, EPTTarget::Lighting1 },
    { EPTTarget::Lighting1, EPTTarget::Guide1, EPTTarget::Guide0, EPTTarget::Lighting0 },
    { EPTTarget::FilterInput, EPTTarget::Guide0, EPTTarget::Guide1, EPTTarget::Filter0 },
    { EPTTarget::FilterInput, EPTTarget::Guide0, EPTTarget::Guide1, EPTTarget::Filter1 },
    { EPTTarget::Filter0, EPTTarget::Guide0, EPTTarget::Guide1, EPTTarget::Filter1 },
    { EPTTarget::Filter1, EPTTarget::Guide0, EPTTarget::Guide1, EPTTarget::Filter0 },
    { EPTTarget::Filter0, EPTTarget::Guide0, EPTTarget::Guide1, EPTTarget::Lighting0 },
    { EPTTarget::Filter0, EPTTarget::Guide0, EPTTarget::Guide1, EPTTarget::Lighting1 },
    { EPTTarget::Lighting0, EPTTarget::Guide0, EPTTarget::Guide1, EPTTarget::CloudNoise },
} };

/* */

/** @brief Size in texels of a per-pixel target. */
[[nodiscard]] Lumen::RHI::FRHIExtent3D ComputeTargetExtent ( const EPTTarget InTarget,
                                                             const Lumen::RHI::FRHIExtent3D &InSlotExtent ) noexcept
{
    const Lumen::Bool bHistory = InTarget == EPTTarget::History or InTarget == EPTTarget::HistoryGuide;
    return { InSlotExtent.Width * Lumen::PathTracing::SlotSide,
             InSlotExtent.Height * Lumen::PathTracing::SlotSide * ( bHistory ? HistoryCopyCount : 1U ), 1U };
}

} // namespace

/**
 * Public
 */

Lumen::RHI::ERHIFormat Lumen::PathTracing::GetTargetFormat ( const EPTTarget InTarget ) noexcept
{
    /**
     * INFO: Images are read and written in the format their shaders declare: these are fixed by the kernels. The history
     *       packs its averages into four integers and the guides a surface into one, which divides by three the memory a
     *       frame moves. The lighting keeps its standard deviation rather than its variance, whose square would
     *       overflow or underflow a half float.
     */
    switch ( InTarget )
    {
    case EPTTarget::History:
        return RHI::ERHIFormat::RGBA32Uint;
    case EPTTarget::HistoryGuide:
    case EPTTarget::Guide0:
    case EPTTarget::Guide1:
        return RHI::ERHIFormat::R32Uint;
    case EPTTarget::Albedo:
        return RHI::ERHIFormat::RGBA8Unorm;
    case EPTTarget::CloudNoise:
        return RHI::ERHIFormat::R8Unorm;
    case EPTTarget::FilterInput:
    case EPTTarget::Filter0:
    case EPTTarget::Filter1:
    case EPTTarget::Lighting0:
    case EPTTarget::Lighting1:
    case EPTTarget::Count:
        break;
    }
    return RHI::ERHIFormat::RGBA16Float;
}

/* */

Lumen::TExpected<Lumen::PathTracing::FPTAccumulationTargets, Lumen::FRendererError>
Lumen::PathTracing::FPTAccumulationTargets::Create ( RHI::IRHIDevice &InDevice,
                                                     const RHI::FRHIExtent3D &InOutputExtent,
                                                     const Float32 InRenderScale,
                                                     FPTTargetLayout InLayout ) noexcept
{
    const RHI::FRHIExtent3D Internal = ComputeInternalExtent( InOutputExtent, InRenderScale );
    LUMEN_EXPECT( CloudNoise, CreateTarget( InDevice, EPTTarget::CloudNoise, { CloudNoiseSide, CloudNoiseSide, 1U } ) );
    LUMEN_EXPECT( Allocated, Allocate( InDevice, Internal, InLayout, std::move( CloudNoise ) ) );

    FPTAccumulationTargets Targets( std::move( InLayout ), InRenderScale, Internal );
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

    LUMEN_EXPECT( Replacement,
                  Allocate( InDevice, NewInternal, Layout, Storage.Textures[static_cast<USize>( EPTTarget::CloudNoise )] ) );
    Storage        = std::move( Replacement );
    InternalExtent = NewInternal;
    OutbResized    = true;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::PathTracing::FPTAccumulationTargets::PrepareFor ( RHI::IRHICommandList &InCommandList,
                                                         const TSpan<const EPTTarget> InSampled,
                                                         const TSpan<const EPTTarget> InAccessed ) noexcept
{
    QueuedTransitions.clear();
    for ( const EPTTarget Target : InSampled )
    {
        QueueTransition( Target, RHI::ERHIResourceState::ShaderResource );
    }
    for ( const EPTTarget Target : InAccessed )
    {
        QueueTransition( Target, RHI::ERHIResourceState::UnorderedAccess );
    }
    if ( not QueuedTransitions.empty() )
    {
        LUMEN_TRY( InCommandList.Transition( { QueuedTransitions.data(), QueuedTransitions.size() } ) );
    }
    return {};
}

/**
 * Private
 */

Lumen::PathTracing::FPTAccumulationTargets::FPTAccumulationTargets ( FPTTargetLayout InLayout,
                                                                     const Float32 InRenderScale,
                                                                     const RHI::FRHIExtent3D &InInternalExtent ) noexcept
    : Layout( std::move( InLayout ) ), RenderScale( InRenderScale ), InternalExtent( InInternalExtent )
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

Lumen::RHI::FRHIExtent3D
Lumen::PathTracing::FPTAccumulationTargets::ComputeSlotExtent ( const RHI::FRHIExtent3D &InInternalExtent ) noexcept
{
    return { ( InInternalExtent.Width + SlotSide - 1U ) / SlotSide, ( InInternalExtent.Height + SlotSide - 1U ) / SlotSide, 1U };
}

/* */

Lumen::TExpected<Lumen::PathTracing::FPTAccumulationTargets::FTargetTexture, Lumen::FRendererError>
Lumen::PathTracing::FPTAccumulationTargets::CreateTarget ( RHI::IRHIDevice &InDevice,
                                                           const EPTTarget InTarget,
                                                           const RHI::FRHIExtent3D &InExtent ) noexcept
{
    RHI::FRHITextureDesc TextureDesc;
    TextureDesc.Extent = InExtent;
    TextureDesc.Format = GetTargetFormat( InTarget );
    TextureDesc.Usage  = RHI::ERHIResourceUsage::UnorderedAccess | RHI::ERHIResourceUsage::ShaderResource;
    LUMEN_EXPECT( Texture, InDevice.CreateTexture( TextureDesc ) );

    RHI::FRHITextureViewDesc ViewDesc;
    ViewDesc.Texture = Texture;
    LUMEN_EXPECT( View, InDevice.CreateTextureView( ViewDesc ) );

    FTargetTexture Target;
    Target.Texture.Emplace( std::move( Texture ) );
    Target.View.Emplace( std::move( View ) );
    return Target;
}

/* */

Lumen::TExpected<Lumen::PathTracing::FPTAccumulationTargets::FTargetStorage, Lumen::FRendererError>
Lumen::PathTracing::FPTAccumulationTargets::Allocate ( RHI::IRHIDevice &InDevice,
                                                       const RHI::FRHIExtent3D &InInternalExtent,
                                                       const FPTTargetLayout &InLayout,
                                                       FTargetTexture InCloudNoise ) noexcept
{
    const RHI::FRHIExtent3D SlotExtent = ComputeSlotExtent( InInternalExtent );

    FTargetStorage Allocated{};
    Allocated.Textures[static_cast<USize>( EPTTarget::CloudNoise )] = std::move( InCloudNoise );
    for ( USize Index = 0ULL; Index < static_cast<USize>( EPTTarget::CloudNoise ); ++Index )
    {
        const EPTTarget Target = static_cast<EPTTarget>( Index );
        LUMEN_EXPECT( Created, CreateTarget( InDevice, Target, ComputeTargetExtent( Target, SlotExtent ) ) );
        Allocated.Textures[Index] = std::move( Created );
    }
    LUMEN_TRY( CreateBindingSets( InDevice, InLayout, Allocated ) );
    return Allocated;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTAccumulationTargets::CreateBindingSets (
    RHI::IRHIDevice &InDevice, const FPTTargetLayout &InLayout, FTargetStorage &InOutStorage ) noexcept
{
    const auto ViewOf = [&InOutStorage] ( const EPTTarget InTarget ) noexcept -> const TSharedRef<RHI::IRHITextureView> &
    {
        return *InOutStorage.Textures[static_cast<USize>( InTarget )].View;
    };

    for ( USize SetIndex = 0ULL; SetIndex < PTBindingSetCount; ++SetIndex )
    {
        /**
         * INFO: Textures then images, each in the order of the LUMEN_PT_BINDING_* units.
         */
        const FSetTargets &Set                                                             = SetTargets[SetIndex];
        const TArray<EPTTarget, FRenderPathTracingShaderSet::SampledTextureCount> Textures = {
            Set.Lighting, Set.PreviousGuide, EPTTarget::Albedo, EPTTarget::CloudNoise };
        const TArray<EPTTarget, FRenderPathTracingShaderSet::StorageImageCount> Images = {
            EPTTarget::History, EPTTarget::HistoryGuide, EPTTarget::Albedo, Set.NextGuide, Set.Output };

        TVector<RHI::FRHIBindingWrite> Writes;
        Writes.reserve( Textures.size() + Images.size() );
        for ( USize Unit = 0ULL; Unit < Textures.size(); ++Unit )
        {
            const Bool bRepeats = Textures[Unit] == EPTTarget::CloudNoise;
            Writes.push_back( RHI::FRHIBindingWrite{
                .Slot     = FirstTextureSlot + static_cast<UInt32>( Unit ),
                .Resource = RHI::FRHICombinedTextureSamplerBinding{ .View    = ViewOf( Textures[Unit] ),
                                                                    .Sampler = bRepeats ? InLayout.RepeatSampler
                                                                                        : InLayout.NearestSampler },
            } );
        }
        for ( USize Unit = 0ULL; Unit < Images.size(); ++Unit )
        {
            Writes.push_back( RHI::FRHIBindingWrite{
                .Slot     = FirstImageSlot + static_cast<UInt32>( Unit ),
                .Resource = RHI::FRHITextureBinding{ .View = ViewOf( Images[Unit] ) },
            } );
        }

        LUMEN_EXPECT( BindingSet, InDevice.CreateBindingSet( InLayout.BindingLayout ) );
        LUMEN_TRY( BindingSet->Write( { Writes.data(), Writes.size() } ) );
        InOutStorage.BindingSets[SetIndex].Emplace( std::move( BindingSet ) );
    }
    return {};
}

/* */

void Lumen::PathTracing::FPTAccumulationTargets::QueueTransition ( const EPTTarget InTarget,
                                                                   const RHI::ERHIResourceState InAfter ) noexcept
{
    FTargetTexture &Target = Storage.Textures[static_cast<USize>( InTarget )];
    if ( Target.State == InAfter and InAfter != RHI::ERHIResourceState::UnorderedAccess )
    {
        return;
    }
    QueuedTransitions.emplace_back( RHI::FRHITextureTransition{
        .Texture          = *Target.Texture,
        .Range            = RHI::FRHISubresourceRange{},
        .Before           = Target.State,
        .After            = InAfter,
        .SourceQueue      = RHI::ERHIQueueType::Graphics,
        .DestinationQueue = RHI::ERHIQueueType::Graphics,
    } );
    Target.State = InAfter;
}
