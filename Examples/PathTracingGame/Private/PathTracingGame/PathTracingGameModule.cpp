/**
 * @file PathTracingGameModule.cpp
 * @brief Scene composition and input-to-engine translation.
 */

#include <PathTracingGame/PathTracingActions.hpp>
#include <PathTracingGame/PathTracingGameModule.hpp>

/**
 * Private
 */

/**
 * Public
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::PathTracingGame::FPathTracingGameModule::OnStartImpl () noexcept
{

    /**
     * INFO: Create the World.
     */

    LUMEN_EXPECT_INTO( World, CallService( Topics::World::Create, FWorldDesc{} ) );

    /**
     * INFO: Open it to the mods, which find it by this name and populate it as guests.
     */
    const FWorldShare WorldShare = { .Name = "Main", .World = World };
    LUMEN_TRY( RegisterWithProvider( Topics::World::Share, WorldShare, Topics::World::UnregisterOwner,
                                     Runtime::EBusTopicNeed::Required ) );

    /**
     * INFO: Create the Camera.
     */

    const FOrbitDesc OrbitDesc{
        .World        = World,
        .InitialState = { .Distance = 9.0F, .Target = Maths::FVec3f{ 0.0F, 0.8F, 0.0F } },
    };
    LUMEN_EXPECT_INTO( Orbit, CallService( Topics::Orbit::Create, OrbitDesc ) );

    /**
     * INFO: Create the Environment. Sky, sun (direction, colour and angular size derived from time and
     *       location) and the analytic cloud layer are engine-owned: only the intent is described here.
     *       Every field has an engine default, so FEnvironmentDesc{ .World = World } is already a valid
     *       daylight scene.
     */

    const FEnvironmentDesc EnvironmentDesc{
        .World  = World,
        .Time   = { .Clock = 14H },
        .Clouds = { .Density = 0.45F },
    };
    LUMEN_EXPECT_INTO( Environment, CallService( Topics::Environment::Create, EnvironmentDesc ) );

    /**
     * INFO: The props are spawned by the PathTracingProps mod at the first frame.
     *       Open the Render Session once that mod haas loaded so its geometries are replayed into the initial session upload
     *       instead of going through dynamic mid-session geometry uploads.
     */

    Subscribe( Topics::Engine::ModuleAttached, this, &FPathTracingGameModule::OnModuleAttached,
               Runtime::EBusTopicNeed::Optional );
    Subscribe( Topics::Engine::ModuleAttachFailed, this, &FPathTracingGameModule::OnModuleAttachFailed,
               Runtime::EBusTopicNeed::Optional );

    /**
     * INFO: Subscribing to input actions.
     */

    LUMEN_TRY( Subscribe( Topics::Action::Atmosphere, this, &FPathTracingGameModule::OnAtmosphereInput ) );
    LUMEN_TRY( Subscribe( Topics::Action::Reset, this, &FPathTracingGameModule::OnResetInput ) );

    LUMEN_LOG_DISPLAY( Log, "Path tracing ready." );
    return {};
}

/**
 * Private
 */

void Lumen::PathTracingGame::FPathTracingGameModule::OnAtmosphereInput ( const FInputAxis2D &InAxis ) noexcept
{
    /* Axes are held state (publishes on change only): the provider integrates these rates per frame. */
    Send( Topics::Environment::Drive, FEnvironmentDriveRequest{ .Target                 = FEnvironmentRef{ Environment },
                                                                .TimeRateHoursPerSecond = InAxis.X * 2.0F,
                                                                .CloudRatePerSecond     = InAxis.Y * 0.5F } );
}

/* */

void Lumen::PathTracingGame::FPathTracingGameModule::OnResetInput () noexcept
{
    Send( Topics::Orbit::Reset, FOrbitResetRequest{ .Target = FOrbitRef{ Orbit } } );
    Send( Topics::Environment::Reset, FEnvironmentResetRequest{ .Target = FEnvironmentRef{ Environment } } );
}

/* */

void Lumen::PathTracingGame::FPathTracingGameModule::OnModuleAttached ( const FEngineModuleRef &InModule ) noexcept
{
    if ( InModule.Name == "Mod.PathTracingProps" )
    {
        OpenRenderSession();
    }
}

/* */

void Lumen::PathTracingGame::FPathTracingGameModule::OnModuleAttachFailed ( const FEngineModuleFailure &InFailure ) noexcept
{
    if ( InFailure.Name == "Mod.PathTracingProps" )
    {
        LUMEN_LOG_WARNING( Log, "PathTracingProps mod failed to load ({}); opening render session without it.",
                           InFailure.Error.Message );
        OpenRenderSession();
    }
}

/* */

void Lumen::PathTracingGame::FPathTracingGameModule::OpenRenderSession () noexcept
{
    if ( Session.IsActive() )
    {
        return;
    }

    /**
     * INFO: Starts path traced; the console switches between the two with Lumen.Renderer.SetTechnique.
     *       No settings of its own: the configured ones apply.
     */
    const FRenderSessionDesc SessionDesc = {
        .World             = World,
        .Technique         = ERenderTechnique::PathTracing,
        .AllowedTechniques = ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing,
    };
    auto Opened = CallService( Topics::Renderer::OpenSession, SessionDesc );
    if ( Opened )
    {
        Session = std::move( *Opened );
        return;
    }
    LUMEN_LOG_WARNING( Log, "Could not open render session: {}", Opened.Error().Message );
}

/* */

LUMEN_REGISTER_GAME_BOOTSTRAP( Lumen::PathTracingGame::FPathTracingGameModule );
