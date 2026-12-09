/**
 * @file TriangleGameModule.cpp
 * @brief Service composition and input-to-journal translation.
 */

#include <TriangleGame/TriangleActor.hpp>
#include <TriangleGame/TriangleGameModule.hpp>
#include <TriangleGame/TriangleTopics.hpp>

#include <Errors/RuntimeErrorConversion.hpp>
#include <Launch/LaunchGameBootstrap.hpp>

#include <Logging/Logger.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>
#include <Services/OrbitService.hpp>

#include <Maths/Vec.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>

/**
 * Private
 */

namespace
{

/**
 * INFO: Authored triangle geometry. It is registered through the Renderer.RegisterGeometry
 *       topic before the session opens; the renderer copies it at registration time, so
 *       these arrays only need to outlive that one synchronous request.
 */

constexpr Lumen::FRenderAssetId TriangleAssetId{ 1ULL };

constexpr Lumen::Maths::FVec3f TrianglePositions[] = {
    Lumen::Maths::FVec3f( 0.0F, 0.62F, 0.0F ),
    Lumen::Maths::FVec3f( -0.62F, -0.45F, 0.0F ),
    Lumen::Maths::FVec3f( 0.62F, -0.45F, 0.0F ),
};
constexpr Lumen::Maths::FVec3f TriangleColors[] = {
    Lumen::Maths::FVec3f( 1.0F, 0.25F, 0.2F ),
    Lumen::Maths::FVec3f( 0.2F, 1.0F, 0.35F ),
    Lumen::Maths::FVec3f( 0.25F, 0.45F, 1.0F ),
};
constexpr Lumen::UInt32 TriangleIndices[] = { 0U, 1U, 2U };

inline Lumen::FRenderGeometryAssetDesc MakeTriangleGeometry () noexcept
{
    return {
        .Id        = TriangleAssetId,
        .Positions = { TrianglePositions },
        .Colors    = { TriangleColors },
        .Indices   = { TriangleIndices },
    };
}

/**
 * INFO: The triangle shaders live in Shaders/ next to this example (Triangle.vert/.frag:
 *       460 core, LUMEN_ATTRIB_* locations 0 and 1, Frame matching the inline-constant
 *       layout the forward pass writes:
 *       {
 *           View,
 *           Projection,
 *           World,
 *       }).
 *       <Lumen/Forward.glsl> itself is owned by the Shaders module and copied flat
 *       beside this executable; its text is registered under its canonical include
 *       name because the copy carries no Lumen/ directory.
 */

/* */

Lumen::FShaderProgramLoaderConfig MakeTriangleShaderLoaderConfig () noexcept
{
    Lumen::FShaderProgramLoaderConfig Config;
    const Lumen::TOptional<Lumen::Filesystem::FPath> ExecutableDirectory = Lumen::Filesystem::GetExecutableDirectory();
    if ( ExecutableDirectory )
    {
        Config.SearchRoots.push_back( ExecutableDirectory->ToString() );

        /**
         * INFO: A missing header surfaces at load time as a located
         *       IncludeNotFound diagnostic, never as silent garbage constants.
         */

        const Lumen::TExpected<Lumen::FString, Lumen::Filesystem::EFileError> ForwardHeader =
            Lumen::Filesystem::FFile::ReadAllText( *ExecutableDirectory / "Forward.glsl" );
        if ( ForwardHeader )
        {
            Config.Environment.VirtualIncludes.insert_or_assign( "Lumen/Forward.glsl", *ForwardHeader );
        }
    }
    Config.SearchRoots.emplace_back( "." );
    return Config;
}

} // namespace

/**
 * Public
 */

const Lumen::FLogCategory Lumen::TriangleGame::TriangleLog( "TriangleGame" );

/* */

Lumen::TriangleGame::FTriangleGameModule::FTriangleGameModule ( Runtime::FEngineBus &InBus ) noexcept
    : FEngineModule( InBus, "TriangleGame" ), ShaderLoader( MakeTriangleShaderLoaderConfig() )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::TriangleGame::FTriangleGameModule::OnStartImpl () noexcept
{
    /**
     * INFO: Create the World
     */

    FWorldDesc Desc;
    Desc.MaxActors        = 16ULL;
    Desc.RenderCapacities = {
        .TransformCapacity = 8ULL,
        .MeshCapacity      = 8ULL,
        .CameraCapacity    = 4ULL,
        .LightCapacity     = 8ULL,
    };

    LUMEN_EXPECT( CreatedWorld, CallService( Topics::World::Create, Desc ) );
    World = std::move( CreatedWorld );

    /**
     * INFO: Spawn Gameplay actor + spatial registration.
     */

    LUMEN_EXPECT( Spawned,
                  World.TrySpawnSpatialActor<ATriangleActor>( Maths::FMat4x4f::Identity(), World.Get()->GetSpatialRegistry() ) );
    Triangle = Spawned->GetId();

    /**
     * INFO: Authored content. ProxyId selects the committed transform;
     *       the mesh record names the geometry registered below.
     */

    FWorldRenderContent &Content = World.Get()->GetRenderContent();
    Content.Meshes.push_back( FRenderMeshRecord{
        .ProxyId         = FRenderProxyId( Triangle ),
        .MeshAssetId     = TriangleAssetId,
        .MaterialAssetId = TriangleAssetId,
    } );

    /**
     * INFO: Orbit camera.
     */

    const FOrbitCameraState OrbitState = {
        .Distance = 4.0F,
        .Target   = Maths::FVec3f( 0.0F, 0.0F, 0.0F ),
    };

    const FOrbitControllerDesc OrbitControllerDesc = {
        .InitialState = OrbitState,
    };

    const FOrbitInitializeDesc OrbitDesc{
        .World      = &World,
        .Controller = OrbitControllerDesc,
    };

    LUMEN_TRY_EXPECT_ERROR( CallService( Topics::Orbit::Initialize, OrbitDesc ) );

    /**
     * INFO: Shaders, geometry, then render session.
     */

    LUMEN_EXPECT( TriangleShaders, ShaderLoader.LoadForwardPassShaderSet( "Triangle" ) );

    LUMEN_TRY_EXPECT_ERROR( CallService( Topics::Renderer::RegisterGeometry, MakeTriangleGeometry() ) );

    const FRenderSessionDesc SessionDesc{
        .World         = &World,
        .Feature       = {},
        .Shaders       = *TriangleShaders,
        .ProxyCapacity = 8ULL,
        .AssetCapacity = 8ULL,
        .Readback      = ERenderReadbackPolicy::WhenHeadless,
    };

    LUMEN_EXPECT( CreatedSession, CallService( Topics::Renderer::OpenSession, SessionDesc ) );
    Session = std::move( CreatedSession );

    /**
     * INFO: Input, diagnostics and the game's own service surface.
     */

    /**
     * NOTE: Optional because the Application module — the Input publisher — is not populated in headless runs.
     *       Mouse orbit and wheel zoom are not subscribed here: the engine orbit module owns them.
     */

    Subscribe<&FTriangleGameModule::OnKeyDown>( Topics::Input::KeyDown, this, Runtime::EBusTopicNeed::Optional );
    Subscribe<&FTriangleGameModule::OnKeyUp>( Topics::Input::KeyUp, this, Runtime::EBusTopicNeed::Optional );
    Subscribe<&FTriangleGameModule::OnTickFailed>( Topics::World::TickFailed, this );
    Subscribe<&FTriangleGameModule::OnRenderStatus>( Topics::Renderer::Status, this, Runtime::EBusTopicNeed::Optional );

    Advertise( Topics::Triangle::SpinChanged );
    Respond( Topics::Triangle::SetSpin, this, &FTriangleGameModule::OnSetSpin );
    Publish( Topics::Triangle::SpinChanged, FTriangleSpinPayload{} );

    LUMEN_LOG_DISPLAY( TriangleLog, "Triangle ready: arrows/WASD spin, mouse orbits, wheel zooms, R resets, Escape quits." );
    return {};
}

/* */

void Lumen::TriangleGame::FTriangleGameModule::OnStopImpl () noexcept
{
    /**
     * INFO: Join the render thread before releasing the world lease; registrations detach after this.
     */
    Session.Reset();
    World.Reset();
}

/**
 * Private
 */

void Lumen::TriangleGame::FTriangleGameModule::OnKeyDown ( const FInputKeyDown &InEvent ) noexcept
{
    if ( InEvent.bIsRepeated )
    {
        return;
    }

    /**
     * INFO: Escape is not handled here: the engine application module publishes
     *       ExitRequested on Escape before Input.KeyDown reaches this handler.
     */

    switch ( InEvent.Key )
    {
    case EKeys::R:
        ResetTriangle();
        return;
    case EKeys::Left:
    case EKeys::A:
        bLeft = true;
        break;
    case EKeys::Right:
    case EKeys::D:
        bRight = true;
        break;
    case EKeys::Up:
    case EKeys::W:
        bUp = true;
        break;
    case EKeys::Down:
    case EKeys::S:
        bDown = true;
        break;
    default:
        return;
    }
    PostSpin();
}

/* */

void Lumen::TriangleGame::FTriangleGameModule::OnKeyUp ( const FInputKeyUp &InEvent ) noexcept
{
    switch ( InEvent.Key )
    {
    case EKeys::Left:
    case EKeys::A:
        bLeft = false;
        break;
    case EKeys::Right:
    case EKeys::D:
        bRight = false;
        break;
    case EKeys::Up:
    case EKeys::W:
        bUp = false;
        break;
    case EKeys::Down:
    case EKeys::S:
        bDown = false;
        break;
    default:
        return;
    }
    PostSpin();
}

/* */

void Lumen::TriangleGame::FTriangleGameModule::OnTickFailed ( EWorldTickError LUMEN_UNUSED InError ) noexcept
{
    /**
     * INFO: The world module already logs each distinct tick failure once;
     *       the game policy here is only to request exit.
     */

    Publish( Topics::Engine::ExitRequested, Runtime::FBusExitRequested{} );
}

/* */

void Lumen::TriangleGame::FTriangleGameModule::OnRenderStatus ( const FRenderFrameStatus &InStatus ) noexcept
{
    if ( not bPresented and InStatus.PresentCount > 0ULL )
    {
        bPresented = true;
        LUMEN_LOG_DISPLAY( TriangleLog, "First frame presented at {}x{}.", InStatus.Extent.Width, InStatus.Extent.Height );
    }
}

/* */

void Lumen::TriangleGame::FTriangleGameModule::OnSetSpin ( const FTriangleSpinPayload &InSpin ) noexcept
{
    ApplySpin( InSpin );
}

/* */

void Lumen::TriangleGame::FTriangleGameModule::PostSpin () noexcept
{
    ApplySpin( FTriangleSpinPayload{
        .YawVelocity   = ( bRight ? SpinSpeed : 0.0F ) - ( bLeft ? SpinSpeed : 0.0F ),
        .PitchVelocity = ( bUp ? SpinSpeed : 0.0F ) - ( bDown ? SpinSpeed : 0.0F ),
    } );
}

/* */

void Lumen::TriangleGame::FTriangleGameModule::ResetTriangle () noexcept
{
    bLeft = bRight = bUp = bDown = false;

    LUMEN_LOG_DISCARD( TriangleLog, CallService( Topics::Orbit::Reset, FOrbitResetRequest{} ), "Orbit reset rejected" );
    PostToTriangle( FMessage::Make( ETriangleMessage::ResetSpin, InvalidActorID ), FTriangleSpinPayload{} );
}

/* */

void Lumen::TriangleGame::FTriangleGameModule::ApplySpin ( const FTriangleSpinPayload &InSpin ) noexcept
{
    PostToTriangle( FMessage::Make( ETriangleMessage::SetSpin, InvalidActorID, InSpin ), InSpin );
}

/* */

void Lumen::TriangleGame::FTriangleGameModule::PostToTriangle ( const FMessage &InMessage,
                                                                const FTriangleSpinPayload &InRetainedSpin ) noexcept
{
    /**
     * INFO: Posts to the world, republishing the retained spin on success.
     */

    const TExpected<void, EWorldPostError> Posted = World.Post( Triangle, InMessage );
    LUMEN_LOG_DISCARD( TriangleLog, Posted, "World.Post rejected" );
    if ( Posted )
    {
        Publish( Topics::Triangle::SpinChanged, InRetainedSpin );
    }
}

/* */

LUMEN_REGISTER_GAME_BOOTSTRAP( Lumen::TriangleGame::FTriangleGameModule );
