/**
 * @file EngineApplicationModuleTests.cpp
 * @brief Functional tests for the native message handler's input translation.
 */

#include <Engine/Modules/EngineApplicationModule.hpp>
#include <Services/InputService.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{
    struct FMouseMoveRecorder final
    {
        TVector<FInputMouseMove> Events;

        void OnMouseMove ( const FInputMouseMove &InEvent ) noexcept
        {
            Events.push_back( InEvent );
        }
    };
} // namespace

LUMEN_TEST( FEngineMessageHandler_MouseMove, PublishesRawDeltasFromProviderHistory )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineApplicationModule Module{ Bus };
    Bus.Advertise( Topics::Input::MouseMove, "Test" );

    FMouseMoveRecorder Recorder;
    FSubscription Subscription = Bus.Subscribe<&FMouseMoveRecorder::OnMouseMove>( Topics::Input::MouseMove, &Recorder, "Test" );
    Runtime::FEngineMessageHandler Handler{ Module };

    Handler.OnMouseMove( 100, 100 );
    Handler.OnMouseMove( 110, 90 );
    Handler.OnMouseMove( 110, 90 );

    LUMEN_CHECK_EQ( Recorder.Events.size(), 3ULL );

    /**
     * INFO: The first move only establishes the provider's position baseline, so its delta is zero
     *       instead of a jump from an arbitrary origin.
     */
    LUMEN_CHECK_EQ( Recorder.Events[0].X, 100 );
    LUMEN_CHECK_EQ( Recorder.Events[0].Y, 100 );
    LUMEN_CHECK_EQ( Recorder.Events[0].DeltaX, 0 );
    LUMEN_CHECK_EQ( Recorder.Events[0].DeltaY, 0 );

    LUMEN_CHECK_EQ( Recorder.Events[1].DeltaX, 10 );
    LUMEN_CHECK_EQ( Recorder.Events[1].DeltaY, -10 );

    LUMEN_CHECK_EQ( Recorder.Events[2].DeltaX, 0 );
    LUMEN_CHECK_EQ( Recorder.Events[2].DeltaY, 0 );
}

} // namespace Lumen
