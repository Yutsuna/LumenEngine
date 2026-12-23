/**
 * @file PathTracingTemporalAccumulationTests.cpp
 * @brief Device-free coverage of the planning of path traced frames: slot rotation, history budget and discards.
 */

#include <Renderer/PathTracing/TemporalAccumulation.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    /**
     * Private
     */

    using namespace PathTracing;

    /** Large enough not to bound the caps under test. */
    constexpr UInt32 TestTargetSamples = 1024U;

    /**
     * @struct FPlanner
     * @brief A state, the view it is asked for and the sample target it aims at.
     */
    struct FPlanner final
    {
        FTemporalAccumulationState State;
        FPTViewKey Key{ .bHasActiveCamera = true };
        FPTCameraParams Camera{
            .Position = Maths::FVec3f{ 0.0F }, .Forward = { 0.0F, 0.0F, -1.0F }, .Right = { 1.0F, 0.0F, 0.0F } };
        UInt32 TargetSamples = TestTargetSamples;

        void MoveCamera ( const Float32 InDistance ) noexcept
        {
            Camera.Position.X += InDistance;
            Key.View = Maths::FMat4x4f::Translate( -Camera.Position );
        }

        [[nodiscard]] FPTFramePlan Plan ( const Bool bInSceneChanged = false ) noexcept
        {
            return State.Plan( Key, Camera, bInSceneChanged, TargetSamples );
        }

        FPTFramePlan RenderFrame () noexcept
        {
            const FPTFramePlan Planned = Plan();
            State.Commit( Planned );
            return Planned;
        }

        /** @brief Renders still frames until every pixel holds InSampleCount samples. */
        void Accumulate ( const UInt32 InSampleCount ) noexcept
        {
            while ( State.GetSampleCount() < InSampleCount )
            {
                static_cast<void>( RenderFrame() );
            }
        }
    };

    /**
     * Public
     */

    LUMEN_TEST( FTemporalAccumulationState, TracesEverySlotFirstThenOnePerFrame )
    {
        FPlanner Planner;
        LUMEN_CHECK_EQ( Planner.RenderFrame().Mode, EPTFrameMode::Full );
        LUMEN_CHECK_EQ( Planner.State.GetSampleCount(), 1U );

        UInt32 VisitedSlots = 0U;
        for ( UInt32 Frame = 0U; Frame < SlotCount; ++Frame )
        {
            LUMEN_CHECK_EQ( Planner.State.GetSampleCount(), 1U );
            const FPTFramePlan Planned = Planner.RenderFrame();
            LUMEN_CHECK_EQ( Planned.Mode, EPTFrameMode::Settled );
            LUMEN_CHECK_EQ( Planned.HistoryFlags, 0U );
            LUMEN_CHECK_EQ( Planned.SampleIndex, Frame + 1U );
            LUMEN_CHECK_EQ( Planned.GetShownImageIndex(), Planned.ImageIndex );
            VisitedSlots |= 1U << Planned.Slot;
        }
        LUMEN_CHECK_EQ( VisitedSlots, ( 1U << SlotCount ) - 1U );
        LUMEN_CHECK_EQ( Planner.State.GetSampleCount(), 2U );
        LUMEN_CHECK_EQ( Planner.Plan().Slots.Round, 1U );
    }

    LUMEN_TEST( FTemporalAccumulationState, CarriesEverySlotToANewCameraThenSettles )
    {
        FPlanner Planner;
        Planner.Accumulate( 40U );

        Planner.MoveCamera( 1.0F );
        for ( UInt32 Frame = 0U; Frame < SlotCount; ++Frame )
        {
            const FPTFramePlan Before = Planner.Plan();
            LUMEN_CHECK_EQ( Planner.State.GetSampleCount(), CameraHistoryLimit );
            LUMEN_CHECK_EQ( Before.Mode, EPTFrameMode::Moving );
            LUMEN_CHECK_EQ( Before.HistoryFlags, HistoryFlagCameraMoved );
            LUMEN_CHECK_EQ( Before.HistoryCount, CameraHistoryLimit );
            LUMEN_CHECK_NOT_EQ( Before.GetShownImageIndex(), Before.ImageIndex );
            LUMEN_CHECK_EQ( Before.PreviousCamera.Position.X, Frame == 0U ? 0.0F : 1.0F );

            Planner.State.Commit( Before );
            const FPTFramePlan After = Planner.Plan();
            LUMEN_CHECK_EQ( After.ImageIndex, Before.GetShownImageIndex() );
            LUMEN_CHECK_EQ( After.Slots.Copies[Before.Slot], Before.Slots.Copies[Before.Slot] ^ 1 );
            LUMEN_CHECK_EQ( After.Slots.Views[Before.Slot].Position.X, 1.0F );
        }
        LUMEN_CHECK_EQ( Planner.Plan().Mode, EPTFrameMode::Settled );
    }

    LUMEN_TEST( FTemporalAccumulationState, FadesEverySlotOnceWhenTheLightChanges )
    {
        FPlanner Planner;
        Planner.Accumulate( 20U );

        Planner.Key.EnvironmentGeneration = 1ULL;
        for ( UInt32 Frame = 0U; Frame < SlotCount; ++Frame )
        {
            const FPTFramePlan Planned = Planner.RenderFrame();
            LUMEN_CHECK_EQ( Planned.Mode, EPTFrameMode::Moving );
            LUMEN_CHECK_EQ( Planned.HistoryFlags, HistoryFlagLightingChanged );
            LUMEN_CHECK_EQ( Planned.HistoryCount, LightingHistoryLimit );
        }
        LUMEN_CHECK_EQ( Planner.State.GetSampleCount(), LightingHistoryLimit + 1U );
        LUMEN_CHECK_EQ( Planner.Plan().Mode, EPTFrameMode::Settled );
    }

    LUMEN_TEST( FTemporalAccumulationState, DiscardsHistoryOnSceneChangeUntilAFullFrameIsSubmitted )
    {
        FPlanner Planner;
        Planner.Accumulate( 10U );

        LUMEN_CHECK_EQ( Planner.Plan( true ).Mode, EPTFrameMode::Full );
        LUMEN_CHECK_EQ( Planner.State.GetSampleCount(), 0U );

        /**
         * INFO: That frame was never submitted: the scene is not reported as changed again, but nothing was traced.
         */
        const FPTFramePlan Retried = Planner.Plan();
        LUMEN_CHECK_EQ( Retried.Mode, EPTFrameMode::Full );
        LUMEN_CHECK_EQ( Retried.HistoryCount, 0U );
        LUMEN_CHECK_EQ( Retried.HistoryFlags, 0U );
        Planner.State.Commit( Retried );
        LUMEN_CHECK_EQ( Planner.Plan().Mode, EPTFrameMode::Settled );
    }

    LUMEN_TEST( FTemporalAccumulationState, PlansTheSameSlotAgainWhenAFrameIsNotSubmitted )
    {
        FPlanner Planner;
        Planner.Accumulate( 2U );
        const FPTFramePlan First  = Planner.Plan();
        const FPTFramePlan Second = Planner.Plan();
        LUMEN_CHECK_EQ( Second.Slot, First.Slot );
        LUMEN_CHECK_EQ( Second.SampleIndex, First.SampleIndex );
        LUMEN_CHECK_EQ( Second.ImageIndex, First.ImageIndex );
    }

    LUMEN_TEST( FTemporalAccumulationState, StopsAtTheTargetAndRetracesEverySlotAfterAChange )
    {
        for ( const UInt32 Target : { 2U, 3U, 16U } )
        {
            FPlanner Planner;
            Planner.TargetSamples = Target;
            Planner.Accumulate( Target );
            LUMEN_CHECK_EQ( Planner.RenderFrame().Mode, EPTFrameMode::Idle );
            LUMEN_CHECK_EQ( Planner.State.GetSampleCount(), Target );

            Planner.MoveCamera( 1.0F );
            UInt32 FrameCount = 0U;
            while ( Planner.Plan().Mode != EPTFrameMode::Idle and FrameCount < Target * SlotCount )
            {
                static_cast<void>( Planner.RenderFrame() );
                ++FrameCount;
            }
            LUMEN_CHECK_TRUE( FrameCount >= SlotCount );
            LUMEN_CHECK_EQ( Planner.State.GetSampleCount(), Target );
            for ( const FPTSlotView &View : Planner.Plan().Slots.Views )
            {
                LUMEN_CHECK_EQ( View.Position.X, 1.0F );
            }
        }
    }

    LUMEN_TEST( FTemporalAccumulationState, KeepsNothingWhenTheTargetIsOneSample )
    {
        FPlanner Planner;
        Planner.TargetSamples = 1U;
        LUMEN_CHECK_EQ( Planner.RenderFrame().Mode, EPTFrameMode::Full );
        LUMEN_CHECK_EQ( Planner.RenderFrame().Mode, EPTFrameMode::Idle );
        Planner.MoveCamera( 1.0F );
        LUMEN_CHECK_EQ( Planner.RenderFrame().Mode, EPTFrameMode::Full );
        LUMEN_CHECK_EQ( Planner.RenderFrame().Mode, EPTFrameMode::Idle );
    }

    LUMEN_TEST( FTemporalAccumulationState, TracesEverySlotOfEveryFrameWithoutAccumulation )
    {
        FPlanner Planner;
        Planner.Key.bAccumulate = false;
        for ( UInt32 Frame = 0U; Frame < 3U; ++Frame )
        {
            LUMEN_CHECK_EQ( Planner.RenderFrame().Mode, EPTFrameMode::Full );
            LUMEN_CHECK_EQ( Planner.State.GetSampleCount(), 1U );
        }
    }

} // namespace

} // namespace Lumen
