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

Lumen::Bool Lumen::PathTracing::FPTViewKey::IsHistoryCompatible ( const FPTViewKey &InOther ) const noexcept
{
    if ( bHasActiveCamera != InOther.bHasActiveCamera or InternalExtent != InOther.InternalExtent or
         MaxBounces != InOther.MaxBounces or bAccumulate != InOther.bAccumulate or
         SkyOverride.HasValue() != InOther.SkyOverride.HasValue() )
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
                                               const FPTCameraParams &InCamera ) noexcept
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
                                                                                        const FPTCameraParams &InCamera,
                                                                                        const Bool bInSceneChanged,
                                                                                        const UInt32 InTargetSamples ) noexcept
{
    const UInt32 HistoryBound = InTargetSamples == 0U ? CameraHistoryLimit : InTargetSamples / 2U;
    const Bool bViewChanged   = not CachedView.HasSameView( InViewKey );
    const Bool bLightChanged  = CachedView.EnvironmentGeneration != InViewKey.EnvironmentGeneration;
    if ( bInSceneChanged or not CachedView.IsHistoryCompatible( InViewKey ) or
         ( HistoryBound == 0U and ( bViewChanged or bLightChanged ) ) )
    {
        ForceReset();
    }
    if ( bViewChanged )
    {
        BoundSamples( Maths::Min( CameraHistoryLimit, HistoryBound ) );
    }
    if ( bLightChanged )
    {
        BoundSamples( Maths::Min( LightingHistoryLimit, HistoryBound ) );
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
    if ( not InViewKey.bAccumulate or not bHistoryValid )
    {
        Planned.Mode = EPTFrameMode::Full;
        return Planned;
    }
    if ( InTargetSamples != 0U and GetSampleCount() >= InTargetSamples )
    {
        Planned.Mode = EPTFrameMode::Idle;
        return Planned;
    }
    PlanSlot( Planned, HistoryBound );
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

    if ( InPlan.Mode == EPTFrameMode::Full )
    {
        for ( UInt32 Slot = 0U; Slot < SlotCount; ++Slot )
        {
            MarkSlotReprojected( Slots, Slot, InPlan.Camera );
            SlotGenerations[Slot] = CachedView.EnvironmentGeneration;
        }
        bHistoryValid = true;
        SlotSamples   = SlotCount;
        return;
    }

    if ( InPlan.Mode == EPTFrameMode::Moving )
    {
        MarkSlotReprojected( Slots, InPlan.Slot, InPlan.Camera );
        SlotGenerations[InPlan.Slot] = CachedView.EnvironmentGeneration;
    }
    ++SlotVisitCount;
    ++SlotSamples;
}

/**
 * Private
 */

void Lumen::PathTracing::FTemporalAccumulationState::PlanSlot ( FPTFramePlan &InOutPlan,
                                                                const UInt32 InHistoryBound ) const noexcept
{
    Bool bSettled = true;
    for ( UInt32 Slot = 0U; Slot < SlotCount; ++Slot )
    {
        bSettled =
            bSettled and IsSlotSeenFrom( Slot, InOutPlan.Camera ) and SlotGenerations[Slot] == CachedView.EnvironmentGeneration;
    }

    const UInt32 Slot        = SlotVisitOrder[SlotVisitCount % SlotCount];
    const Bool bCameraMoved  = not IsSlotSeenFrom( Slot, InOutPlan.Camera );
    const Bool bLightChanged = SlotGenerations[Slot] != CachedView.EnvironmentGeneration;

    InOutPlan.Mode         = bSettled ? EPTFrameMode::Settled : EPTFrameMode::Moving;
    InOutPlan.Slot         = Slot;
    InOutPlan.HistoryCount = Maths::Min( bLightChanged ? LightingHistoryLimit : CameraHistoryLimit, InHistoryBound );
    InOutPlan.HistoryFlags = ( bCameraMoved ? HistoryFlagCameraMoved : 0U ) | ( bLightChanged ? HistoryFlagLightingChanged : 0U );
}

/* */

Lumen::Bool Lumen::PathTracing::FTemporalAccumulationState::IsSlotSeenFrom ( const UInt32 InSlot,
                                                                             const FPTCameraParams &InCamera ) const noexcept
{
    const FPTSlotView &View = Slots.Views[InSlot];

    return BitwiseEqual( View.Position, InCamera.Position ) and BitwiseEqual( View.Forward, InCamera.Forward ) and
           BitwiseEqual( View.Right, InCamera.Right );
}
