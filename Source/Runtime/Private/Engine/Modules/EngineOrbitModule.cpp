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
    Subscribe<&FEngineOrbitModule::OnMouseDown>( Topics::Input::MouseDown, this, EBusTopicNeed::Optional );
    Subscribe<&FEngineOrbitModule::OnMouseUp>( Topics::Input::MouseUp, this, EBusTopicNeed::Optional );
    Subscribe<&FEngineOrbitModule::OnMouseMove>( Topics::Input::MouseMove, this, EBusTopicNeed::Optional );
    Subscribe<&FEngineOrbitModule::OnMouseWheel>( Topics::Input::MouseWheel, this, EBusTopicNeed::Optional );
    Subscribe<&FEngineOrbitModule::OnWindowExtent>( Topics::Window::Extent, this, EBusTopicNeed::Optional );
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
Lumen::Runtime::FEngineOrbitModule::OnInitialize ( const FOrbitInitializeDesc &InDesc ) noexcept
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
     * INFO: The handle is borrowed for this synchronous request; the world and journal pointers it
     *       hands out are only dereferenced here, and the lease copy below keeps them valid afterwards.
     *       A valid handle guarantees both pointers are non-null, so no second check is needed.
     */
    if ( InDesc.World == nullptr or not InDesc.World->IsValid() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Orbit initialization requires a valid world handle." );
    }
    bInitializeAttempted          = true;
    FWorld *World                 = InDesc.World->Get();
    FWorldIngressJournal *Journal = InDesc.World->GetJournal();

    LUMEN_TRY_EXPECT_ERROR( Orbit.Initialize( *World, *Journal, Aspect, InDesc.Controller ) );
    WorldLease   = InDesc.World->GetLease();
    bInitialized = true;
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineOrbitModule::OnReset ( const FOrbitResetRequest & ) noexcept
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
    LUMEN_TRY_EXPECT_ERROR( Orbit.Reset() );
    return {};
}

/* */

Lumen::Bool Lumen::Runtime::FEngineOrbitModule::HasLiveWorld () const noexcept
{
    /**
     * INFO: The owner releasing its handle unschedules the world and nulls the lease owner; the retained
     *       lease copy keeps the storage valid, but journal appends would go nowhere, so a released
     *       world is treated as uninitialized by every forwarding handler.
     */
    return WorldLease.IsValid() and WorldLease->Owner != nullptr;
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
