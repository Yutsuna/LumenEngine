/**
 * @file EngineOrbitModule.cpp
 * @brief Engine orbit camera provider behind the Orbit service topics.
 */

#include <Engine/Modules/EngineOrbitModule.hpp>

#include <Engine/Modules/EngineWorldLease.hpp>

#include <Errors/RuntimeErrorConversion.hpp>
#include <Logging/Logger.hpp>

LUMEN_LOG_DEFINE_CATEGORY( LogRuntimeOrbit, "RuntimeOrbit" );

/**
 * Public
 */

Lumen::Runtime::FEngineOrbitModule::FEngineOrbitModule ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus, "Orbit" ), Config( InConfig )
{
    /* */
}

/* */

Lumen::Runtime::FEngineOrbitModule::~FEngineOrbitModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineOrbitModule::OnStartImpl () noexcept
{
    /**
     * INFO: Input and extent subscriptions are optional needs: in headless runs the application and
     *       window providers are not populated, and the orbit camera simply never receives events.
     */

    Respond( Topics::Orbit::Initialize, this, &FEngineOrbitModule::OnInitialize );
    Respond( Topics::Orbit::Reset, this, &FEngineOrbitModule::OnReset );
    Subscribe( Topics::Input::MouseDown, this, &FEngineOrbitModule::OnMouseDown, EBusTopicNeed::Optional );
    Subscribe( Topics::Input::MouseUp, this, &FEngineOrbitModule::OnMouseUp, EBusTopicNeed::Optional );
    Subscribe( Topics::Input::MouseMove, this, &FEngineOrbitModule::OnMouseMove, EBusTopicNeed::Optional );
    Subscribe( Topics::Input::MouseWheel, this, &FEngineOrbitModule::OnMouseWheel, EBusTopicNeed::Optional );
    Subscribe( Topics::Window::Extent, this, &FEngineOrbitModule::OnWindowExtent, EBusTopicNeed::Optional );
    return {};
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnStopImpl () noexcept
{
    /**
     * INFO: Gates first, lease second: no forwarding handler may reach the controller once its world
     *       storage starts being released.
     */
    bInitialized         = false;
    bInitializeAttempted = false;
    bDragging            = false;
    WorldLease.Reset();
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineOrbitModule::OnInitialize ( const FBusRequestContext &, const FOrbitInitializeDesc &InDesc ) noexcept
{
    if ( bInitialized ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Orbit camera is already initialized; a second camera would duplicate the active camera." );
    }
    if ( bInitializeAttempted ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Orbit camera initialization already failed once and is not retryable; restart the runtime." );
    }

    /**
     * INFO: Retain the descriptor lease locally first: it keeps the world and journal storage alive
     *       for the whole initialization, and the pointers are taken from that retained lease. A
     *       validity check raced against Get()/GetJournal() would be unsafe instead: both return
     *       nullptr once closure is requested, so a concurrent close between the check and the
     *       calls would turn the dereferences below into null dereferences. Closure requested
     *       after the check is still safe: the retained lease keeps the storage valid and
     *       HasLiveWorld() stops all forwarding from then on.
     */
    const TSharedPtr<Internal::FWorldLease> Lease = InDesc.World.GetLease();
    if ( not Lease.IsValid() or Lease->IsCloseRequested() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Orbit initialization requires a valid world handle." );
    }
    bInitializeAttempted          = true;
    FWorld *World                 = &Lease->World;
    FWorldIngressJournal *Journal = &Lease->Journal;

    LUMEN_TRY( Orbit.Initialize( *World, *Journal, Aspect, InDesc.Controller ) );
    WorldLease   = Lease;
    bInitialized = true;
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineOrbitModule::OnReset ( const FBusRequestContext &,
                                                                                   const FOrbitResetRequest & ) noexcept
{
    if ( not bInitialized ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState, "Orbit camera is not initialized." );
    }
    if ( not HasLiveWorld() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Orbit camera world was released by its owner." );
    }
    LUMEN_TRY( Orbit.Reset() );
    return {};
}

/* */

Lumen::Bool Lumen::Runtime::FEngineOrbitModule::HasLiveWorld () const noexcept
{
    /**
     * INFO: Owner closure unschedules the world. The retained lease keeps its storage valid, but
     *       journal appends would go nowhere, so every forwarding handler treats it as closed.
     */
    return WorldLease.IsValid() and not WorldLease->IsCloseRequested();
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnMouseDown ( const FInputMouseDown &InEvent ) noexcept
{
    if ( InEvent.Button == EMouseButton::Left and HasLiveWorld() )
    {
        bDragging = true;
    }
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnMouseUp ( const FInputMouseUp &InEvent ) noexcept
{
    if ( InEvent.Button == EMouseButton::Left )
    {
        bDragging = false;
    }
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnMouseMove ( const FInputMouseMove &InEvent ) noexcept
{
    if ( not bDragging or not HasLiveWorld() )
    {
        return;
    }

    /**
     * INFO: Sensitivity is consumer policy: the provider published raw deltas, this module scales them
     *       by the configured mouse sensitivity before the orbit controller sees them.
     */
    const Float32 Sensitivity = Config.InputConfig.MouseSensitivity;
    LUMEN_LOG_DISCARD(
        LogRuntimeOrbit,
        Orbit.Drag( static_cast<Float32>( InEvent.DeltaX ) * Sensitivity, static_cast<Float32>( InEvent.DeltaY ) * Sensitivity ),
        "Orbit drag journal append rejected" );
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnMouseWheel ( const FInputMouseWheel &InEvent ) noexcept
{
    if ( not HasLiveWorld() )
    {
        return;
    }

    /**
     * INFO: Wheel deltas are discrete zoom steps and are intentionally not scaled by mouse sensitivity,
     *       which applies to pointer motion only.
     */
    LUMEN_LOG_DISCARD( LogRuntimeOrbit, Orbit.Zoom( static_cast<Float32>( InEvent.Delta ) ),
                       "Orbit zoom journal append rejected" );
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnWindowExtent ( const FRenderExtent3D &InExtent ) noexcept
{
    if ( not InExtent.IsValid() )
    {
        return;
    }

    const Float32 NewAspect = static_cast<Float32>( InExtent.Width ) / static_cast<Float32>( InExtent.Height );
    if ( NewAspect == Aspect )
    {
        return;
    }

    /**
     * INFO: Before initialization the extent only records the aspect the camera will start with.
     *       Afterwards the aspect is committed only once the resize journal append succeeds, so a
     *       transient failure (full journal) is retried by the next publication of the same extent
     *       instead of being permanently lost behind the equality guard.
     */
    if ( not bInitialized )
    {
        Aspect = NewAspect;
        return;
    }
    if ( not HasLiveWorld() )
    {
        return;
    }

    const TExpected<void, EWorldIngressError> Resized = Orbit.Resize( NewAspect );
    LUMEN_LOG_DISCARD( LogRuntimeOrbit, Resized, "Orbit resize journal append rejected" );
    if ( Resized )
    {
        Aspect = NewAspect;
    }
}
