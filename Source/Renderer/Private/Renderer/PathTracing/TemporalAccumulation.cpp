/**
 * @file TemporalAccumulation.cpp
 * @brief Implements the planning of path traced frames.
 */

#include <Renderer/PathTracing/TemporalAccumulation.hpp>
#include <Templates/Bit.hpp>

#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

/** Order the slots are visited in: the diagonal first, so that two frames already sample every row and column. */
constexpr Lumen::TArray<Lumen::UInt32, Lumen::PathTracing::SlotCount> SlotVisitOrder = { 0U, 3U, 1U, 2U };

} // namespace

/**
 * Public
 */

Lumen::Bool Lumen::PathTracing::HasSameIntegrator ( const FPathTracingDesc &InSettingsA,
                                                    const FPathTracingDesc &InSettingsB ) noexcept
{
    return InSettingsA.MaxBounces == InSettingsB.MaxBounces and
           InSettingsA.RussianRouletteDepth == InSettingsB.RussianRouletteDepth and
           InSettingsA.MaxRadiance == InSettingsB.MaxRadiance and InSettingsA.RayEpsilon == InSettingsB.RayEpsilon and
           InSettingsA.Regularization == InSettingsB.Regularization and InSettingsA.Light == InSettingsB.Light and
           InSettingsA.bAccumulate == InSettingsB.bAccumulate;
}

/* */

Lumen::Bool Lumen::PathTracing::FPTViewKey::IsHistoryCompatible ( const FPTViewKey &InOther ) const noexcept
{
    if ( bHasActiveCamera != InOther.bHasActiveCamera or InternalExtent != InOther.InternalExtent or
         not HasSameIntegrator( Settings, InOther.Settings ) or SkyOverride.HasValue() != InOther.SkyOverride.HasValue() )
    {
        return false;
    }
    if ( SkyOverride and not BitwiseEqual( *SkyOverride, *InOther.SkyOverride ) )
    {
        return false;
    }
    return BitwiseEqual( Projection, InOther.Projection );
}

/* */

Lumen::Bool Lumen::PathTracing::FPTViewKey::HasSameView ( const FPTViewKey &InOther ) const noexcept
{
    return BitwiseEqual( View, InOther.View );
}

/* */

void Lumen::PathTracing::MarkSlotReprojected ( FPTSlotParams &InOutSlots,
                                               const UInt32 InSlot,
                                               const Lighting::FCameraParams &InCamera ) noexcept
{
    InOutSlots.Copies[InSlot] ^= 1;
    InOutSlots.Views[InSlot] = FPTSlotView{
        .Position = InCamera.Position,
        .Forward  = InCamera.Forward,
        .Right    = InCamera.Right,
    };
}

/* */

Lumen::PathTracing::FPTFramePlan Lumen::PathTracing::FTemporalAccumulationState::Plan ( const FPTViewKey &InViewKey,
                                                                                        const Lighting::FCameraParams &InCamera,
                                                                                        const Bool bInSceneChanged ) noexcept
{
    const FPathTracingDesc &Settings = InViewKey.Settings;
    const FPathTracingDesc &Previous = CachedView.Settings;
    const UInt32 TargetSamples       = Settings.TargetSamples;
    const UInt32 HistoryBound        = TargetSamples == 0U ? Maths::MaxValue<UInt32> : TargetSamples / 2U;
    const Bool bViewChanged          = not CachedView.HasSameView( InViewKey );
    const Bool bLightChanged         = CachedView.EnvironmentGeneration != InViewKey.EnvironmentGeneration;

    /**
     * INFO: The denoiser reads the unfiltered lighting of every slot, which is only kept while it runs: when it starts
     *       again there is none to read.
     */
    const Bool bDenoiserStarts = Settings.bDenoise and not Previous.bDenoise;
    const Bool bDenoiserChanged =
        Settings.bDenoise != Previous.bDenoise or ( Settings.bDenoise and Settings.Denoise != Previous.Denoise );
    if ( bInSceneChanged or bDenoiserStarts or not CachedView.IsHistoryCompatible( InViewKey ) or
         ( HistoryBound == 0U and ( bViewChanged or bLightChanged ) ) )
    {
        ForceReset();
    }
    if ( bViewChanged )
    {
        BoundSamples( Maths::Min( Settings.History.CameraLimit, HistoryBound ) );
    }
    if ( bLightChanged )
    {
        BoundSamples( Maths::Min( Settings.History.LightingLimit, HistoryBound ) );
    }
    if ( bDenoiserChanged and TargetSamples != 0U )
    {
        BoundSamples( TargetSamples - 1U );
    }
    CachedView = InViewKey;

    FPTFramePlan Planned{
        .SampleIndex    = TraceCount,
        .ImageIndex     = ImageIndex,
        .Camera         = InCamera,
        .PreviousCamera = bHistoryValid ? ImageCamera : InCamera,
        .Slots          = Slots,
    };
    Planned.Slots.Round = SlotVisitCount / SlotCount;
    if ( not Settings.bAccumulate or not bHistoryValid )
    {
        Planned.Mode = EPTFrameMode::Full;
        return Planned;
    }
    if ( TargetSamples != 0U and GetSampleCount() >= TargetSamples )
    {
        Planned.Mode = EPTFrameMode::Idle;
        return Planned;
    }
    PlanSlots( Planned, HistoryBound );
    return Planned;
}

/* */

void Lumen::PathTracing::FTemporalAccumulationState::Commit ( const FPTFramePlan &InPlan ) noexcept
{
    if ( InPlan.Mode == EPTFrameMode::Idle )
    {
        return;
    }
    ++TraceCount;
    ImageIndex  = InPlan.GetShownImageIndex();
    ImageCamera = InPlan.Camera;

    const UInt32 FirstSlot   = InPlan.GetFirstSlot();
    const UInt32 TracedCount = InPlan.GetSlotCount();
    if ( InPlan.Mode != EPTFrameMode::Settled )
    {
        for ( UInt32 Slot = FirstSlot; Slot < FirstSlot + TracedCount; ++Slot )
        {
            MarkSlotReprojected( Slots, Slot, InPlan.Camera );
            SlotGenerations[Slot] = CachedView.EnvironmentGeneration;
        }
    }
    if ( InPlan.Mode == EPTFrameMode::Full )
    {
        bHistoryValid = true;
        SlotSamples   = SlotCount;
        return;
    }
    SlotVisitCount += TracedCount;
    SlotSamples += TracedCount;
}

/**
 * Private
 */

void Lumen::PathTracing::FTemporalAccumulationState::PlanSlots ( FPTFramePlan &InOutPlan,
                                                                 const UInt32 InHistoryBound ) const noexcept
{
    const FPathTracingHistorySettings &History = CachedView.Settings.History;

    InOutPlan.bEverySlot = not CachedView.Settings.bInterleave;
    InOutPlan.Slot       = SlotVisitOrder[SlotVisitCount % SlotCount];

    Bool bSettled      = true;
    Bool bCameraMoved  = false;
    Bool bLightChanged = false;
    for ( UInt32 Slot = 0U; Slot < SlotCount; ++Slot )
    {
        const Bool bSlotMoved = not IsSlotSeenFrom( Slot, InOutPlan.Camera );
        const Bool bSlotRelit = SlotGenerations[Slot] != CachedView.EnvironmentGeneration;
        const Bool bTraced    = InOutPlan.bEverySlot or Slot == InOutPlan.Slot;

        bSettled      = bSettled and not bSlotMoved and not bSlotRelit;
        bCameraMoved  = bCameraMoved or ( bTraced and bSlotMoved );
        bLightChanged = bLightChanged or ( bTraced and bSlotRelit );
    }

    InOutPlan.Mode         = bSettled ? EPTFrameMode::Settled : EPTFrameMode::Moving;
    InOutPlan.HistoryCount = Maths::Min( bLightChanged ? History.LightingLimit : History.CameraLimit, InHistoryBound );
    InOutPlan.HistoryFlags = ( bCameraMoved ? HistoryFlagCameraMoved : 0U ) | ( bLightChanged ? HistoryFlagLightingChanged : 0U );
}

/* */

Lumen::Bool
Lumen::PathTracing::FTemporalAccumulationState::IsSlotSeenFrom ( const UInt32 InSlot,
                                                                 const Lighting::FCameraParams &InCamera ) const noexcept
{
    const FPTSlotView &View = Slots.Views[InSlot];

    return BitwiseEqual( View.Position, InCamera.Position ) and BitwiseEqual( View.Forward, InCamera.Forward ) and
           BitwiseEqual( View.Right, InCamera.Right );
}
