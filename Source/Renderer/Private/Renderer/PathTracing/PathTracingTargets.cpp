/**
 * @file PathTracingTargets.cpp
 * @brief Implements allocation, resize and barrier transitions of accumulation targets.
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
 * Public
 */

Lumen::TExpected<Lumen::PathTracing::FPTAccumulationTargets, Lumen::FRendererError>
Lumen::PathTracing::FPTAccumulationTargets::Create ( RHI::IRHIDevice &InDevice,
                                                     const RHI::FRHIExtent3D &InOutputExtent,
                                                     const Float32 InRenderScale,
                                                     TSharedRef<RHI::IRHIBindingLayout> InTextureLayout,
                                                     TSharedRef<RHI::IRHISampler> InSampler,
                                                     const UInt32 InTextureSlot ) noexcept
{
    const RHI::FRHIExtent3D Internal = ComputeInternalExtent( InOutputExtent, InRenderScale );
    LUMEN_EXPECT( Allocated, AllocateSlots( InDevice, Internal, InTextureLayout, InSampler, InTextureSlot ) );

    FPTAccumulationTargets Targets( std::move( InTextureLayout ), std::move( InSampler ), InTextureSlot, InRenderScale,
                                    Internal );
    Targets.Slots = std::move( Allocated );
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

    LUMEN_EXPECT( Replacement, AllocateSlots( InDevice, NewInternal, TextureLayout, Sampler, TextureSlot ) );
    Slots          = std::move( Replacement );
    InternalExtent = NewInternal;
    OutbResized    = true;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTAccumulationTargets::TransitionTo (
    RHI::IRHICommandList &InCommandList, const USize InSlotIndex, const RHI::ERHIResourceState InAfter ) noexcept
{
    FTargetSlot &Slot = Slots[InSlotIndex];
    if ( Slot.State == InAfter )
    {
        return {};
    }

    const RHI::FRHITransition Transition = RHI::FRHITextureTransition{
        .Texture          = *Slot.Texture,
        .Range            = RHI::FRHISubresourceRange{},
        .Before           = Slot.State,
        .After            = InAfter,
        .SourceQueue      = RHI::ERHIQueueType::Graphics,
        .DestinationQueue = RHI::ERHIQueueType::Graphics,
    };
    LUMEN_TRY( InCommandList.Transition( { &Transition, 1ULL } ) );
    Slot.State = InAfter;
    return {};
}

/**
 * Private
 */

Lumen::PathTracing::FPTAccumulationTargets::FPTAccumulationTargets ( TSharedRef<RHI::IRHIBindingLayout> InTextureLayout,
                                                                     TSharedRef<RHI::IRHISampler> InSampler,
                                                                     const UInt32 InTextureSlot,
                                                                     const Float32 InRenderScale,
                                                                     const RHI::FRHIExtent3D &InInternalExtent ) noexcept
    : TextureLayout( std::move( InTextureLayout ) ), Sampler( std::move( InSampler ) ), TextureSlot( InTextureSlot ),
      RenderScale( InRenderScale ), InternalExtent( InInternalExtent )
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

Lumen::TExpected<Lumen::TArray<Lumen::PathTracing::FPTAccumulationTargets::FTargetSlot, 2U>, Lumen::FRendererError>
Lumen::PathTracing::FPTAccumulationTargets::AllocateSlots ( RHI::IRHIDevice &InDevice,
                                                            const RHI::FRHIExtent3D &InInternalExtent,
                                                            const TSharedRef<RHI::IRHIBindingLayout> &InTextureLayout,
                                                            const TSharedRef<RHI::IRHISampler> &InSampler,
                                                            const UInt32 InTextureSlot ) noexcept
{
    TArray<FTargetSlot, 2U> Allocated{};
    for ( USize Index = 0ULL; Index < 2ULL; ++Index )
    {
        const RHI::FRHITextureDesc TextureDesc{
            .Extent         = InInternalExtent,
            .Format         = RHI::ERHIFormat::RGBA32Float,
            .Usage          = RHI::ERHIResourceUsage::RenderTarget | RHI::ERHIResourceUsage::ShaderResource,
            .InitialState   = RHI::ERHIResourceState::Common,
            .OptimizedClear = RHI::FRHIColorClearValue{},
        };
        LUMEN_EXPECT( Texture, InDevice.CreateTexture( TextureDesc ) );

        RHI::FRHITextureViewDesc ViewDesc;
        ViewDesc.Texture = Texture;
        LUMEN_EXPECT( View, InDevice.CreateTextureView( ViewDesc ) );

        LUMEN_EXPECT( BindingSet, InDevice.CreateBindingSet( InTextureLayout ) );
        const RHI::FRHIBindingWrite Write{
            .Slot     = InTextureSlot,
            .Resource = RHI::FRHICombinedTextureSamplerBinding{ .View = View, .Sampler = InSampler },
        };
        LUMEN_TRY( BindingSet->Write( { &Write, 1ULL } ) );

        Allocated[Index].Texture.Emplace( std::move( Texture ) );
        Allocated[Index].View.Emplace( std::move( View ) );
        Allocated[Index].SampleBindingSet.Emplace( std::move( BindingSet ) );
        Allocated[Index].State = RHI::ERHIResourceState::Common;
    }
    return Allocated;
}
