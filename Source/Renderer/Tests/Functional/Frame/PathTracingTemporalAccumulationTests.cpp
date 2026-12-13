/**
 * @file PathTracingTemporalAccumulationTests.cpp
 * @brief Device-free coverage of the path tracing history budget: discard, camera and lighting caps.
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

    /** @brief Runs InFrameCount still frames with InKey so that the history holds that many samples. */
    void AccumulateStill ( FTemporalAccumulationState &InOutState, const FPTViewKey &InKey, const UInt32 InFrameCount ) noexcept
    {
        for ( UInt32 Frame = 0U; Frame < InFrameCount; ++Frame )
        {
            static_cast<void>( InOutState.Apply( InKey, false, true, TestTargetSamples ) );
            InOutState.Commit( true, true );
        }
    }

    /**
     * Public
     */

    LUMEN_TEST( FTemporalAccumulationState, CapsHistoryAndFlagsLightingChangeOnNewEnvironmentGeneration )
    {
        FTemporalAccumulationState State;
        FPTViewKey Key{ .bHasActiveCamera = true };
        AccumulateStill( State, Key, 20U );
        LUMEN_CHECK_EQ( State.GetSampleCount(), 20U );
        LUMEN_CHECK_FALSE( State.HasLightingChanged() );

        Key.EnvironmentGeneration = 1ULL;
        LUMEN_CHECK_FALSE( State.Apply( Key, false, true, TestTargetSamples ) );
        LUMEN_CHECK_TRUE( State.HasLightingChanged() );
        LUMEN_CHECK_EQ( State.GetSampleCount(), LightingHistoryLimit );

        State.Commit( true, true );
        LUMEN_CHECK_FALSE( State.Apply( Key, false, true, TestTargetSamples ) );
        LUMEN_CHECK_FALSE( State.HasLightingChanged() );
    }

    LUMEN_TEST( FTemporalAccumulationState, CapsHistoryOnCameraMoveWithoutFlaggingLighting )
    {
        FTemporalAccumulationState State;
        FPTViewKey Key{ .bHasActiveCamera = true };
        AccumulateStill( State, Key, 40U );

        Key.View = Maths::FMat4x4f::Translate( Maths::FVec3f{ 1.0F, 0.0F, 0.0F } );
        LUMEN_CHECK_FALSE( State.Apply( Key, false, true, TestTargetSamples ) );
        LUMEN_CHECK_FALSE( State.HasLightingChanged() );
        LUMEN_CHECK_EQ( State.GetSampleCount(), CameraHistoryLimit );
    }

    LUMEN_TEST( FTemporalAccumulationState, DiscardsHistoryOnSceneChangeWithoutFlaggingLighting )
    {
        FTemporalAccumulationState State;
        FPTViewKey Key{ .bHasActiveCamera = true };
        AccumulateStill( State, Key, 10U );

        Key.EnvironmentGeneration = 1ULL;
        LUMEN_CHECK_TRUE( State.Apply( Key, true, true, TestTargetSamples ) );
        LUMEN_CHECK_FALSE( State.HasLightingChanged() );
        LUMEN_CHECK_EQ( State.GetSampleCount(), 0U );
    }

} // namespace

} // namespace Lumen
