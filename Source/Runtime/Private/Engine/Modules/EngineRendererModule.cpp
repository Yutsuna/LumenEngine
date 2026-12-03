/**
 * @file EngineRendererModule.cpp
 * @brief Implementation of Engine Renderer Module.
 */

#include <Engine/Modules/EngineRendererModule.hpp>

/**
 * Public
 */

Lumen::Runtime::FEngineRendererModule::FEngineRendererModule ( FEngineBus &InBus,
                                                               const Launch::FLaunchEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus, "Renderer" ), Config( &InConfig )
{
    /* */
}

Lumen::Runtime::FEngineRendererModule::~FEngineRendererModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRendererModule::OnStart () noexcept
{
    Advertise( Topics::Renderer::State );
    Advertise( Topics::Renderer::Status );

    Respond( Topics::Renderer::OpenSession, this, &FEngineRendererModule::OnOpenSession );
    Respond( Topics::Renderer::Resize, this, &FEngineRendererModule::OnRequestResize );

    /**
     * NOTE: Window dependency is optional because headless is legal. The replay fills Window during Subscribe.
     */
    Subscribe( Topics::Window::State, this, &FEngineRendererModule::OnWindowState, EBusTopicNeed::Optional );
    Subscribe( Topics::Frame::PreRender, this, &FEngineRendererModule::OnTickPreRender );

    /**
     * INFO: Backend create the device from Config + Surface (already filled by replay if window).
     */
    PublishState();

    return {};
}

void Lumen::Runtime::FEngineRendererModule::OnStop () noexcept
{
    if ( ActiveSession.IsValid() ) [[likely]]
    {
        CloseSession( *ActiveSession );
        ActiveSession.Reset();
    }

    Withdraw( Topics::Renderer::State );
    FEngineModule::OnStop();
}

/**
 * Private
 */

void Lumen::Runtime::FEngineRendererModule::OnTickPreRender ( const FBusFrameTick &InTick ) noexcept
{
    /**
     * Backend: Pump the session, then publish the frame status.
     */

    /** Publish( Topics::Renderer::Status, FrameStatus ); */
}

void Lumen::Runtime::FEngineRendererModule::OnWindowState ( const FWindowState &InState ) noexcept
{
    Window         = InState;
    Surface.Extent = InState.Extent;

    /**
     * Backend: if ActiveSession, resize the device/session.
     */

    PublishState();
}

Lumen::FOpenSessionResult Lumen::Runtime::FEngineRendererModule::OnOpenSession ( const FRenderSessionDesc &InDesc ) noexcept
{
    /**
     * Backend: validate InDesc.World( Lease ), copy feature, create FRenderSessionState + worker.
     */

    /** Publish( Topics::Renderer::Status, FrameStatus ); */
    return MakeUnexpected( ERendererError::InvalidDesc ); /**< Placeholder */
}

Lumen::FResizeResult Lumen::Runtime::FEngineRendererModule::OnRequestResize ( const Maths::FVec2i &InExtent ) noexcept
{
    Surface.Extent = InExtent;

    /**
     * Backend: applique le resize au device/session.
     */
    PublishState();
    return {};
}

void Lumen::Runtime::FEngineRendererModule::CloseSession ( Internal::FRenderSessionState &InState ) noexcept
{
    /** Backend: join the render thread before releasing the lease world. */
}

void Lumen::Runtime::FEngineRendererModule::PublishState () noexcept
{
    Publish( Topics::Renderer::State, FRendererState{ Surface.Extent, /*DeviceDescription*/ FString(), Backend } );
}
