/**
 * @file EngineModuleAttachTests.cpp
 * @brief Functional tests for owned module names and live attach/detach.
 */

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Tests/UnitTest.hpp>

#include <exception>

namespace Lumen
{

namespace
{

    inline constexpr Runtime::TBusRequestTopic<Int32, Int32> Probe{ .Name = "Tests.Probe" };
    inline constexpr Runtime::TBusEventTopic<Int32> Nobody{ .Name = "Tests.Nobody" };

    struct FProbeLog
    {
        UInt32 Starts  = 0U;
        UInt32 Stops   = 0U;
        UInt32 Updates = 0U;
    };

    struct FProbeDesc
    {
        FProbeLog *Log       = nullptr;
        Int32 Factor         = 2;
        Bool bRespond        = false;
        Bool bRequireNobody  = false;
        Bool bDetachesItself = false;
    };

    class FProbeModule final : public Runtime::FEngineModule
    {
    public:

        FProbeModule ( Runtime::FEngineBus &InBus, const FStringView InName, const FProbeDesc &InDesc ) noexcept
            : FEngineModule( InBus, InName ), Desc( InDesc )
        {
            /* */
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            ++Desc.Log->Starts;
            Subscribe( Topics::Frame::Update, this, &FProbeModule::OnUpdate );
            if ( Desc.bRespond )
            {
                Respond( Probe, this, &FProbeModule::OnProbe );
            }
            if ( Desc.bRequireNobody )
            {
                Subscribe( Nobody, this, &FProbeModule::OnNobody );
            }
            return {};
        }

        void OnStopImpl () noexcept override
        {
            ++Desc.Log->Stops;
        }

    private:

        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            ++Desc.Log->Updates;
            if ( Desc.bDetachesItself )
            {
                Send( Topics::Engine::DetachModule, FEngineModuleRef{ .Name = FString( GetName() ) } );
            }
        }

        [[nodiscard]] Int32 OnProbe ( const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept
        {
            return InValue * Desc.Factor;
        }

        void OnNobody ( const Int32 & ) noexcept
        {
            /* */
        }

        FProbeDesc Desc;
    };

    /** @brief Runs one scripted step per frame, from Frame.Update, and records module events. */
    struct FFrameDriver
    {
        Runtime::FEngineRuntime *Engine        = nullptr;
        TFunction<void( UInt32 InFrame )> Step = {};
        UInt32 Frame                           = 0U;
        TVector<FString> Attached              = {};
        TVector<FString> Detached              = {};
        TVector<FString> Failed                = {};
        std::exception_ptr Assertion           = {}; /**< A failed check cannot unwind a frame: rethrown after it. */

        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            try
            {
                Step( ++Frame );
            }
            catch ( ... )
            {
                Assertion = std::current_exception();
                Engine->RequestExit();
            }
        }
        void OnAttached ( const FEngineModuleRef &InModule ) noexcept
        {
            Attached.push_back( InModule.Name );
        }
        void OnDetached ( const FEngineModuleRef &InModule ) noexcept
        {
            Detached.push_back( InModule.Name );
        }
        void OnFailed ( const FEngineModuleFailure &InFailure ) noexcept
        {
            Failed.push_back( InFailure.Name );
        }

        void Run ()
        {
            Runtime::FEngineBus &Bus   = Engine->GetBus();
            const FSubscription Update = Bus.Subscribe<&FFrameDriver::OnUpdate>( Topics::Frame::Update, this, "Driver" );
            const FSubscription OnAttach =
                Bus.Subscribe<&FFrameDriver::OnAttached>( Topics::Engine::ModuleAttached, this, "Driver" );
            const FSubscription OnDetach =
                Bus.Subscribe<&FFrameDriver::OnDetached>( Topics::Engine::ModuleDetached, this, "Driver" );
            const FSubscription OnFailure =
                Bus.Subscribe<&FFrameDriver::OnFailed>( Topics::Engine::ModuleAttachFailed, this, "Driver" );
            const auto Ran = Engine->Run();
            if ( Assertion )
            {
                std::rethrow_exception( Assertion );
            }
            LUMEN_CHECK_HAS_VALUE( Ran );
        }
    };

    [[nodiscard]] Runtime::FEngineConfig MakeAttachConfig ( const UInt64 InMaxFrames ) noexcept
    {
        Runtime::FEngineConfig Config;
        Config.RuntimeConfig.bHeadless      = true;
        Config.RuntimeConfig.MaxFrames      = InMaxFrames;
        Config.RenderingConfig.MaxFrameRate = 0U;
        return Config;
    }

    [[nodiscard]] TUniquePtr<Runtime::FEngineModule>
    MakeProbe ( Runtime::FEngineRuntime &InEngine, const FStringView InName, const FProbeDesc &InDesc ) noexcept
    {
        return MakeUnique<FProbeModule>( InEngine.GetBus(), InName, InDesc );
    }

} // namespace

LUMEN_TEST( FEngineRuntime_Attach, StartsAtTheNextFrameAndReceivesItsUpdate )
{
    FProbeLog Log;
    Runtime::FEngineRuntime Engine( MakeAttachConfig( 3ULL ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );

    FFrameDriver Driver{ .Engine = &Engine };
    Driver.Step = [&Engine, &Log] ( const UInt32 InFrame )
    {
        if ( InFrame == 1U )
        {
            LUMEN_CHECK_HAS_VALUE( Engine.AttachModule( MakeProbe( Engine, "Mod.A", { .Log = &Log } ) ) );
            LUMEN_CHECK_EQ( Log.Starts, 0U );
        }
        if ( InFrame == 2U )
        {
            LUMEN_CHECK_EQ( Log.Starts, 1U );
        }
    };
    Driver.Run();

    LUMEN_CHECK_EQ( Log.Updates, 2U );
    LUMEN_CHECK_EQ( Log.Stops, 1U );
    LUMEN_CHECK_EQ( Driver.Attached.size(), 1ULL );
}

LUMEN_TEST( FEngineRuntime_Attach, DetachRemovesEveryRegistrationAndTheNameIsReusable )
{
    FProbeLog First;
    FProbeLog Second;
    Runtime::FEngineRuntime Engine( MakeAttachConfig( 5ULL ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );
    LUMEN_CHECK_HAS_VALUE( Engine.AttachModule( MakeProbe( Engine, "Mod.A", { .Log = &First, .bRespond = true } ) ) );

    FFrameDriver Driver{ .Engine = &Engine };
    Driver.Step = [&Engine, &First, &Second] ( const UInt32 InFrame )
    {
        Runtime::FEngineBus &Bus = Engine.GetBus();
        if ( InFrame == 1U )
        {
            const auto Reply = Bus.Request( Probe, 21 );
            LUMEN_CHECK_HAS_VALUE( Reply );
            LUMEN_CHECK_EQ( *Reply, 42 );
            Engine.DetachModule( "Mod.A" );
        }
        if ( InFrame == 2U )
        {
            LUMEN_CHECK_EQ( First.Stops, 1U );
            LUMEN_CHECK_HAS_ERROR( Bus.Request( Probe, 21 ) );
            LUMEN_CHECK_HAS_VALUE(
                Engine.AttachModule( MakeProbe( Engine, "Mod.A", { .Log = &Second, .Factor = 3, .bRespond = true } ) ) );
        }
        if ( InFrame == 3U )
        {
            const auto Reply = Bus.Request( Probe, 21 );
            LUMEN_CHECK_HAS_VALUE( Reply );
            LUMEN_CHECK_EQ( *Reply, 63 );

            /** NOTE: Replace in one frame: the queue applies the detach before the attach. */
            Engine.DetachModule( "Mod.A" );
            LUMEN_CHECK_HAS_VALUE(
                Engine.AttachModule( MakeProbe( Engine, "Mod.A", { .Log = &First, .Factor = 4, .bRespond = true } ) ) );
        }
        if ( InFrame == 4U )
        {
            const auto Reply = Bus.Request( Probe, 21 );
            LUMEN_CHECK_HAS_VALUE( Reply );
            LUMEN_CHECK_EQ( *Reply, 84 );
        }
    };
    Driver.Run();

    LUMEN_CHECK_EQ( First.Updates, 3U );
    LUMEN_CHECK_EQ( Second.Updates, 1U );
    LUMEN_CHECK_EQ( Driver.Detached.size(), 2ULL );
}

LUMEN_TEST( FEngineRuntime_Attach, RefusesTakenNamesWithoutTouchingTheLiveModule )
{
    FProbeLog Live;
    FProbeLog Intruder;
    Runtime::FEngineRuntime Engine( MakeAttachConfig( 3ULL ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );
    LUMEN_CHECK_HAS_VALUE( Engine.AttachModule( MakeProbe( Engine, "Mod.A", { .Log = &Live, .bRespond = true } ) ) );

    const auto Queued = Engine.AttachModule( MakeProbe( Engine, "Mod.A", { .Log = &Intruder } ) );
    LUMEN_CHECK_HAS_ERROR( Queued );
    LUMEN_CHECK( Queued.Error().Message.find( "Mod.A" ) != FString::npos );

    FFrameDriver Driver{ .Engine = &Engine };
    Driver.Step = [&Engine, &Intruder] ( const UInt32 InFrame )
    {
        if ( InFrame == 1U )
        {
            LUMEN_CHECK_HAS_ERROR( Engine.AttachModule( MakeProbe( Engine, "Mod.A", { .Log = &Intruder } ) ) );
            LUMEN_CHECK_HAS_ERROR( Engine.AttachModule( MakeProbe( Engine, "Input", { .Log = &Intruder } ) ) );
            LUMEN_CHECK_HAS_ERROR( Engine.AttachModule( MakeProbe( Engine, "Runtime", { .Log = &Intruder } ) ) );
        }
        if ( InFrame == 2U )
        {
            LUMEN_CHECK_HAS_VALUE( Engine.GetBus().Request( Probe, 1 ) );
        }
    };
    Driver.Run();

    LUMEN_CHECK_EQ( Intruder.Starts, 0U );
    LUMEN_CHECK_EQ( Live.Updates, 3U );
}

LUMEN_TEST( FEngineRuntime_Attach, RefusesToDetachAProvider )
{
    Runtime::FEngineRuntime Engine( MakeAttachConfig( 3ULL ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );

    FFrameDriver Driver{ .Engine = &Engine };
    Driver.Step = [&Engine] ( const UInt32 InFrame )
    {
        if ( InFrame == 1U )
        {
            Engine.DetachModule( "Input" );
        }
        if ( InFrame == 2U )
        {
            /** NOTE: Still the only owner of its name, so the provider is still registered. */
            FProbeLog Log;
            LUMEN_CHECK_HAS_ERROR( Engine.AttachModule( MakeProbe( Engine, "Input", { .Log = &Log } ) ) );
        }
    };
    Driver.Run();

    LUMEN_CHECK_EQ( Driver.Detached.size(), 0ULL );
}

LUMEN_TEST( FEngineRuntime_Attach, UnmetRequiredWiringRejectsOnlyThatModule )
{
    FProbeLog Broken;
    FProbeLog Healthy;
    Runtime::FEngineRuntime Engine( MakeAttachConfig( 4ULL ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );

    FFrameDriver Driver{ .Engine = &Engine };
    Driver.Step = [&Engine, &Broken, &Healthy] ( const UInt32 InFrame )
    {
        if ( InFrame == 1U )
        {
            LUMEN_CHECK_HAS_VALUE( Engine.AttachModule(
                MakeProbe( Engine, "Mod.Broken", { .Log = &Broken, .bRespond = true, .bRequireNobody = true } ) ) );
        }
        if ( InFrame == 2U )
        {
            LUMEN_CHECK_HAS_ERROR( Engine.GetBus().Request( Probe, 1 ) );
            LUMEN_CHECK_HAS_VALUE(
                Engine.AttachModule( MakeProbe( Engine, "Mod.Healthy", { .Log = &Healthy, .bRespond = true } ) ) );
        }
        if ( InFrame == 3U )
        {
            /** NOTE: The detached responder's entry is free for another module. */
            LUMEN_CHECK_HAS_VALUE( Engine.GetBus().Request( Probe, 1 ) );
        }
    };
    Driver.Run();

    LUMEN_CHECK_EQ( Broken.Stops, 1U );
    LUMEN_CHECK_EQ( Broken.Updates, 0U );
    LUMEN_CHECK_EQ( Healthy.Updates, 2U );
    LUMEN_CHECK_EQ( Driver.Failed.size(), 1ULL );
    LUMEN_CHECK( Driver.Failed.front() == "Mod.Broken" );
}

LUMEN_TEST( FEngineRuntime_Attach, BusRequestBuildsTheModuleAndItCanDetachItself )
{
    FProbeLog Log;
    Runtime::FEngineRuntime Engine( MakeAttachConfig( 4ULL ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );

    FFrameDriver Driver{ .Engine = &Engine };
    Driver.Step = [&Engine, &Log] ( const UInt32 InFrame )
    {
        if ( InFrame != 1U )
        {
            return;
        }
        const auto Create = [&Log] ( Runtime::FEngineBus &InBus ) -> TUniquePtr<Runtime::FEngineModule>
        {
            return MakeUnique<FProbeModule>( InBus, "Mod.Self", FProbeDesc{ .Log = &Log, .bDetachesItself = true } );
        };

        const auto Misnamed = Engine.GetBus().Request( Topics::Engine::AttachModule,
                                                       FEngineModuleFactory{ .Name = "Mod.Other", .Create = Create } );
        LUMEN_CHECK_HAS_VALUE( Misnamed );
        LUMEN_CHECK_HAS_ERROR( *Misnamed );

        const auto Accepted =
            Engine.GetBus().Request( Topics::Engine::AttachModule, FEngineModuleFactory{ .Name = "Mod.Self", .Create = Create } );
        LUMEN_CHECK_HAS_VALUE( Accepted );
        LUMEN_CHECK_HAS_VALUE( *Accepted );
    };
    Driver.Run();

    LUMEN_CHECK_EQ( Log.Starts, 1U );
    LUMEN_CHECK_EQ( Log.Updates, 1U );
    LUMEN_CHECK_EQ( Log.Stops, 1U );
    LUMEN_CHECK_EQ( Driver.Detached.size(), 1ULL );
}

LUMEN_TEST( FEngineBus_Validate, ScopedCheckIgnoresOthersAndDetachLiftsAMismatch )
{
    Runtime::FEngineBus Bus;
    const auto Handler = [] ( const Runtime::FBusRequestContext &, const Int32 &InValue ) noexcept -> Int32
    {
        return InValue;
    };
    const FSubscription Responder = Bus.Respond( Probe, Handler, "Provider" );

    constexpr Runtime::TBusRequestTopic<FString, Int32> Foreign{ .Name = "Tests.Probe" };
    const FSubscription Rejected = Bus.Respond( Foreign, [] ( const Runtime::FBusRequestContext &, const FString & ) noexcept
    {
        return 0;
    }, "Offender" );

    LUMEN_CHECK_HAS_ERROR( Bus.Validate( "Offender" ) );
    LUMEN_CHECK_HAS_VALUE( Bus.Validate( "Bystander" ) );
    LUMEN_CHECK_HAS_ERROR( Bus.Request( Probe, 1 ) );

    Bus.Detach( "Offender" );
    LUMEN_CHECK_HAS_VALUE( Bus.Validate() );
    LUMEN_CHECK_HAS_VALUE( Bus.Request( Probe, 1 ) );
}

} // namespace Lumen
