/**
 * @file Module.cpp
 * @brief Lumina composition root: world, camera actor, input adapter and render session.
 */

#include <LogLumina.hpp>
#include <LuminaError.hpp>
#include <Module.hpp>

#include <Actor/OrbitCameraActor.hpp>
#include <Presentation/WindowTitle.hpp>
#include <Rendering/RenderSession.hpp>
#include <Subscribers/OrbitInputSubscriber.hpp>
#include <Subscribers/RenderEventsSubscriber.hpp>

/**
 * Public
 */

LUMEN_REGISTER_MODULE( Lumen::FLuminaModule )
const Lumen::FLogCategory Lumen::LogLumina{ "Lumina" };

Lumen::Launch::TLaunchResult<void> Lumen::FLuminaModule::Initialize () noexcept
{
    LUMEN_TRY_EXPECT_ERROR( CreateWorld() );
    LUMEN_TRY_EXPECT_ERROR( CreateActors() );
    LUMEN_TRY_EXPECT_ERROR( CreatePresentation() );
    LUMEN_TRY_EXPECT_ERROR( OpenRenderSession() );
    LUMEN_TRY_EXPECT_ERROR( CreateSubscribers() );

    LUMEN_LOG_INFO( LogLumina, "Lumina path tracer started on '{}'.", Deps.Renderer->GetDeviceDescription() );
    Title->Update( 0ULL );
    return {};
}

void Lumen::FLuminaModule::OnBound ( Launch::IInputService &InInput ) noexcept
{
    if ( InputSubscriber.IsValid() and Camera != nullptr )
    {
        InputSubscriber->Bind( InInput, *Camera );
    }
}

void Lumen::FLuminaModule::OnUnbound ( Launch::IInputService LUMEN_UNUSED &InInput ) noexcept
{
    if ( InputSubscriber.IsValid() )
    {
        InputSubscriber->Unbind();
    }
}

Lumen::FLuminaModule::~FLuminaModule () noexcept
{
    if ( RenderSubscriber.IsValid() )
    {
        RenderSubscriber->Unsubscribe();
    }
}

/**
 * Private
 */

Lumen::Launch::TLaunchResult<void> Lumen::FLuminaModule::CreateWorld () noexcept
{
    LUMEN_EXPECT( CreatedWorld, Deps.Worlds->CreateWorld( FWorldDesc{
                                    .WorkerCount             = 1U,
                                    .MaxFixedStepsPerTick    = 8U,
                                    .MaxActors               = 2ULL,
                                    .DeferredCommandCapacity = 16ULL,
                                    .ActorOutboxCapacity     = 4ULL,
                                    .EmissionCapacity        = 16ULL,
                                    .FixedDeltaTime          = GetConfig().FixedStep,
                                    .RenderCapacities        = { .TransformCapacity = 1ULL, .CameraCapacity = 1ULL },
                                } ) );
    World = std::move( CreatedWorld );
    return {};
}

Lumen::Launch::TLaunchResult<Lumen::Float32> Lumen::FLuminaModule::GetInitialAspectRatio () const noexcept
{
    const Maths::FVec2i InitialSize = Deps.Renderer->GetExtent();
    if ( InitialSize.X <= 0 or InitialSize.Y <= 0 )
    {
        return LuminaFailure( InvalidExtentMessage );
    }
    return static_cast<Float32>( InitialSize.X ) / static_cast<Float32>( InitialSize.Y );
}

Lumen::Launch::TLaunchResult<void> Lumen::FLuminaModule::CreateActors () noexcept
{
    LUMEN_EXPECT( AspectRatio, GetInitialAspectRatio() );

    return ToLaunchResult( World.Get()->TrySpawnActor<AOrbitCameraActor>(), SpawnFailureMessage )
        .AndThen( [this, AspectRatio] ( const TSharedRef<AOrbitCameraActor> &InActor ) noexcept -> Launch::TLaunchResult<void>
    {
        LUMEN_TRY_EXPECT_ERROR(
            ToLaunchResult( InActor->InitializeCamera( *World.Get(), *World.GetJournal(), AspectRatio ), CameraFailureMessage ) );
        Camera = InActor.Get();
        return {};
    } );
}

Lumen::Launch::TLaunchResult<void> Lumen::FLuminaModule::CreatePresentation () noexcept
{
    Title         = MakeUnique<FLuminaWindowTitle>( Deps.Window.Get() );
    RenderSession = MakeUnique<FLuminaRenderSession>( World );
    return {};
}

Lumen::Launch::TLaunchResult<void> Lumen::FLuminaModule::OpenRenderSession () noexcept
{
    LUMEN_TRY_EXPECT_ERROR( RenderSession->Open( *Deps.Renderer ) );
    return {};
}

Lumen::Launch::TLaunchResult<void> Lumen::FLuminaModule::CreateSubscribers () noexcept
{
    RenderSubscriber = MakeUnique<FLuminaRenderEventsSubscriber>( *Camera, *Title );
    RenderSubscriber->Subscribe( *Deps.Renderer );
    InputSubscriber = MakeUnique<FLuminaOrbitInputSubscriber>();
    return {};
}
