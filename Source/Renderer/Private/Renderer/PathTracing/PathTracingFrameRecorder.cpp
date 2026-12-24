/**
 * @file PathTracingFrameRecorder.cpp
 * @brief Implements the recording of one path traced frame.
 */

#include <Renderer/Lighting/EnvironmentParams.hpp>
#include <Renderer/PathTracing/PathTracingFrameRecorder.hpp>

#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>

#include <cstddef>

/**
 * Private
 */

namespace
{

/** Pixels in a row of the block one invocation group works on. Trace numbers its 64 invocations itself. */
constexpr Lumen::UInt32 BlockSide = 8U;
/** The same for the wavelet kernels: FineWavelet covers its block with one invocation per pixel of the slot. */
constexpr Lumen::UInt32 WaveletBlockSide = 16U;

/* */

constexpr Lumen::UInt32 DivideRoundingUp ( const Lumen::UInt32 InValue, const Lumen::UInt32 InDivisor ) noexcept
{
    return ( InValue + InDivisor - 1U ) / InDivisor;
}

/* */

/** @brief Bytes of one part of the frame parameters, as an inline constant write expects them. */
template <typename TParams> Lumen::TSpan<const Lumen::Byte> ParamBytes ( const TParams &InParams ) noexcept
{
    return { reinterpret_cast<const Lumen::Byte *>( &InParams ), sizeof( InParams ) };
}

} // namespace

/**
 * Public
 */

Lumen::PathTracing::FPTFrameRecorder::FPTFrameRecorder ( RHI::IRHICommandList &InCommandList,
                                                         const FPTPipelines &InPipelines,
                                                         FPTAccumulationTargets &InTargets,
                                                         const TSharedRef<RHI::IRHIBindingSet> &InSceneBindingSet,
                                                         const FPTFrameParams &InParams,
                                                         const FPathTracingDesc &InSettings ) noexcept
    : CommandList( InCommandList ), Pipelines( InPipelines ), Targets( InTargets ), SceneBindingSet( InSceneBindingSet ),
      Params( InParams ), CoarsePassCount( InSettings.bDenoise ? InSettings.Denoise.PassCount : 0U )
{
    /* */
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTFrameRecorder::BakeCloudNoise () noexcept
{
    const EPTTarget Accessed[] = { EPTTarget::CloudNoise };

    LUMEN_TRY( Targets.PrepareFor( CommandList, {}, Accessed ) );
    return Dispatch( EPathTracingKernel::CloudNoise, EPTBindingSet::CloudNoise,
                     { Lighting::CloudNoiseSide, Lighting::CloudNoiseSide, 1U }, BlockSide );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::PathTracing::FPTFrameRecorder::TraceFrame ( const FPTFramePlan &InPlan ) noexcept
{
    switch ( InPlan.Mode )
    {
    case EPTFrameMode::Settled:
        return TraceSettledFrame( InPlan );
    case EPTFrameMode::Moving:
    case EPTFrameMode::Full:
        return TraceNewImage( InPlan );
    case EPTFrameMode::Idle:
        break;
    }
    return {};
}

/**
 * Private
 */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::PathTracing::FPTFrameRecorder::TraceSettledFrame ( const FPTFramePlan &InPlan ) noexcept
{
    /**
     * INFO: Nothing moved: the traced pixels are replaced in the image already shown, the others keep theirs.
     */
    const EPTTarget Image       = SelectOfPair( EPTTarget::Lighting0, InPlan.ImageIndex );
    const EPTBindingSet ToImage = SelectOfPair( EPTBindingSet::Compose0, InPlan.ImageIndex ^ 1U );
    const EPTBindingSet ToInput = SelectOfPair( EPTBindingSet::Trace0, InPlan.ImageIndex );
    const Bool bDenoise         = CoarsePassCount > 0U;

    Params.Slots.Flags = SlotsFlagSettled;
    LUMEN_TRY( ForEachSlot( InPlan, [&] () noexcept
    {
        return Trace( bDenoise ? ToInput : ToImage, bDenoise ? EPTTarget::FilterInput : Image );
    } ) );
    if ( not bDenoise )
    {
        return {};
    }

    /**
     * INFO: The first pass reads every slot around a pixel: all the traced ones must have gone through it before the wide
     *       passes reuse the texture it reads and the one it writes.
     */
    LUMEN_TRY( ForEachSlot( InPlan, [&] () noexcept
    {
        return FilterFine();
    } ) );
    return ForEachSlot( InPlan, [&] () noexcept
    {
        return FilterCoarse( InPlan.ImageIndex, false );
    } );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::PathTracing::FPTFrameRecorder::TraceNewImage ( const FPTFramePlan &InPlan ) noexcept
{
    const Bool bDenoise     = CoarsePassCount > 0U;
    const Bool bHasHistory  = InPlan.Mode == EPTFrameMode::Moving;
    const UInt32 NextImage  = InPlan.GetShownImageIndex();
    const EPTTarget Output  = bDenoise ? EPTTarget::FilterInput : SelectOfPair( EPTTarget::Lighting0, NextImage );
    const EPTBindingSet Set = SelectOfPair( bDenoise ? EPTBindingSet::Trace0 : EPTBindingSet::Compose0, InPlan.ImageIndex );

    Params.Slots.Flags = ( InPlan.bEverySlot ? SlotsFlagComplete : 0U ) | ( bDenoise and bHasHistory ? SlotsFlagSmooth : 0U );

    const auto TraceSlot = [&] () noexcept -> TExpected<void, FRendererError>
    {
        LUMEN_TRY( Reproject( InPlan.ImageIndex, Set, Output ) );
        return Trace( Set, Output );
    };
    LUMEN_TRY( ForEachSlot( InPlan, TraceSlot ) );
    if ( bDenoise )
    {
        /**
         * INFO: Reprojecting a history already blends the slots over neighbouring pixels, and the wide passes take it from
         *       there. Without one the first pass does, for every slot before the wide passes reuse its textures.
         */
        if ( not bHasHistory )
        {
            LUMEN_TRY( ForEachSlot( InPlan, [&] () noexcept
            {
                return FilterFine();
            } ) );
        }
        LUMEN_TRY( ForEachSlot( InPlan, [&] () noexcept
        {
            return FilterCoarse( NextImage, bHasHistory );
        } ) );
    }
    return Compose( InPlan.ImageIndex );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTFrameRecorder::Reproject (
    const UInt32 InImageIndex, const EPTBindingSet InSet, const EPTTarget InOutput ) noexcept
{
    const EPTTarget Sampled[]  = { SelectOfPair( EPTTarget::Lighting0, InImageIndex ), EPTTarget::CloudNoise };
    const EPTTarget Accessed[] = { EPTTarget::History, EPTTarget::HistoryGuide, EPTTarget::Albedo, InOutput };
    LUMEN_TRY( Targets.PrepareFor( CommandList, Sampled, Accessed ) );
    LUMEN_TRY( Dispatch( EPathTracingKernel::Reproject, InSet, Targets.GetSlotExtent(), BlockSide ) );

    MarkSlotReprojected( Params.Slots, static_cast<UInt32>( Params.Slots.Slot ), Params.Camera );
    bSlotParamsStale = true;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTFrameRecorder::Trace ( const EPTBindingSet InSet,
                                                                                            const EPTTarget InOutput ) noexcept
{
    const EPTTarget Sampled[]  = { EPTTarget::CloudNoise };
    const EPTTarget Accessed[] = { EPTTarget::History, EPTTarget::HistoryGuide, EPTTarget::Albedo, InOutput };
    LUMEN_TRY( Targets.PrepareFor( CommandList, Sampled, Accessed ) );
    return Dispatch( EPathTracingKernel::Trace, InSet, Targets.GetSlotExtent(), BlockSide );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTFrameRecorder::FilterFine () noexcept
{
    const RHI::FRHIExtent3D SlotExtent = Targets.GetSlotExtent();
    const EPTTarget Sampled[]          = { EPTTarget::FilterInput };
    const EPTTarget Accessed[]         = { EPTTarget::HistoryGuide, EPTTarget::Filter1 };
    LUMEN_TRY( Targets.PrepareFor( CommandList, Sampled, Accessed ) );
    return Dispatch( EPathTracingKernel::FineWavelet, EPTBindingSet::InputToFilter1,
                     { SlotExtent.Width * SlotSide, SlotExtent.Height * SlotSide, 1U }, WaveletBlockSide );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::PathTracing::FPTFrameRecorder::FilterCoarse ( const UInt32 InImageIndex, const Bool bInUnfiltered ) noexcept
{
    /**
     * INFO: Even passes read Filter1, where FilterFine left its result, and write Filter0; odd ones do the opposite. The
     *       last is odd: it reads Filter0 and writes the image instead.
     */
    for ( UInt32 Index = 0U; Index < CoarsePassCount; ++Index )
    {
        const Bool bFromInput = bInUnfiltered and Index == 0U;
        const Bool bToImage   = Index + 1U == CoarsePassCount;

        const EPTTarget Input = bFromInput ? EPTTarget::FilterInput : SelectOfPair( EPTTarget::Filter0, Index ^ 1U );
        const EPTTarget Output =
            bToImage ? SelectOfPair( EPTTarget::Lighting0, InImageIndex ) : SelectOfPair( EPTTarget::Filter0, Index );
        EPTBindingSet Set = SelectOfPair( EPTBindingSet::Filter0ToFilter1, Index ^ 1U );
        if ( bFromInput )
        {
            Set = EPTBindingSet::InputToFilter0;
        }
        else if ( bToImage )
        {
            Set = SelectOfPair( EPTBindingSet::Filter0ToLighting0, InImageIndex );
        }

        const EPTTarget Sampled[]  = { Input };
        const EPTTarget Accessed[] = { EPTTarget::HistoryGuide, Output };
        LUMEN_TRY( Targets.PrepareFor( CommandList, Sampled, Accessed ) );

        Params.Denoise.Step       = static_cast<Int32>( SlotSide << Index );
        Params.Denoise.bFirstPass = bFromInput ? 1U : 0U;
        bFilterParamsStale        = true;
        LUMEN_TRY( Dispatch( EPathTracingKernel::CoarseWavelet, Set, Targets.GetSlotExtent(), WaveletBlockSide ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTFrameRecorder::Compose ( const UInt32 InImageIndex ) noexcept
{
    const RHI::FRHIExtent3D SlotExtent = Targets.GetSlotExtent();
    const EPTTarget Sampled[]          = { SelectOfPair( EPTTarget::Lighting0, InImageIndex ),
                                           SelectOfPair( EPTTarget::Guide0, InImageIndex ), EPTTarget::CloudNoise };
    const EPTTarget Accessed[]         = {
        EPTTarget::HistoryGuide,
        EPTTarget::Albedo,
        SelectOfPair( EPTTarget::Guide0, InImageIndex ^ 1U ),
        SelectOfPair( EPTTarget::Lighting0, InImageIndex ^ 1U ),
    };

    LUMEN_TRY( Targets.PrepareFor( CommandList, Sampled, Accessed ) );
    return Dispatch( EPathTracingKernel::Compose, SelectOfPair( EPTBindingSet::Compose0, InImageIndex ),
                     { SlotExtent.Width * SlotSide, SlotExtent.Height * SlotSide, 1U }, BlockSide );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTFrameRecorder::Dispatch ( const EPathTracingKernel InKernel,
                                                                                               const EPTBindingSet InSet,
                                                                                               const RHI::FRHIExtent3D &InExtent,
                                                                                               const UInt32 InBlockSide ) noexcept
{
    LUMEN_TRY( CommandList.SetPipeline( Pipelines.GetKernel( InKernel ) ) );
    LUMEN_TRY( CommandList.SetBindingSet( SceneBindingSetIndex, SceneBindingSet ) );
    LUMEN_TRY( CommandList.SetBindingSet( TargetBindingSetIndex, Targets.GetBindingSet( InSet ) ) );
    LUMEN_TRY( UploadParams() );
    LUMEN_TRY( CommandList.Dispatch( { .GroupCountX = DivideRoundingUp( InExtent.Width, InBlockSide ),
                                       .GroupCountY = DivideRoundingUp( InExtent.Height, InBlockSide ),
                                       .GroupCountZ = 1U } ) );
    ++DispatchCount;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTFrameRecorder::UploadParams () noexcept
{
    if ( bFrameParamsStale )
    {
        LUMEN_TRY( CommandList.SetInlineConstants( FrameParamStages, 0U, ParamBytes( Params ) ) );
    }
    else
    {
        if ( bSlotParamsStale )
        {
            LUMEN_TRY( CommandList.SetInlineConstants( FrameParamStages, static_cast<UInt32>( offsetof( FPTFrameParams, Slots ) ),
                                                       ParamBytes( Params.Slots ) ) );
        }
        if ( bFilterParamsStale )
        {
            LUMEN_TRY( CommandList.SetInlineConstants(
                FrameParamStages, static_cast<UInt32>( offsetof( FPTFrameParams, Denoise ) ), ParamBytes( Params.Denoise ) ) );
        }
    }
    bFrameParamsStale  = false;
    bSlotParamsStale   = false;
    bFilterParamsStale = false;
    return {};
}
