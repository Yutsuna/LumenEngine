/**
 * @file EngineOrbitModule.cpp
 * @brief Engine orbit camera provider behind the Orbit service topics.
 */

#include <Engine/Modules/EngineOrbitModule.hpp>

#include <Engine/Modules/EngineOrbitLeaseState.hpp>
#include <Engine/Modules/EngineWorldLease.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>
#include <Errors/RuntimeErrorConversion.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>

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
     * INFO: Input, focus and extent subscriptions are optional needs: in headless runs the
     *       application and window providers are not populated, and the cameras simply never
     *       receive events.
     */

    Advertise( Topics::Orbit::Reset );
    Respond( Topics::Orbit::Create, this, &FEngineOrbitModule::OnCreate );
    Subscribe( Topics::Orbit::Reset, this, &FEngineOrbitModule::OnReset );
    Subscribe( Topics::Input::MouseDown, this, &FEngineOrbitModule::OnMouseDown, EBusTopicNeed::Optional );
    Subscribe( Topics::Input::MouseUp, this, &FEngineOrbitModule::OnMouseUp, EBusTopicNeed::Optional );
    Subscribe( Topics::Input::MouseMove, this, &FEngineOrbitModule::OnMouseMove, EBusTopicNeed::Optional );
    Subscribe( Topics::Input::MouseWheel, this, &FEngineOrbitModule::OnMouseWheel, EBusTopicNeed::Optional );
    Subscribe( Topics::Input::FocusChanged, this, &FEngineOrbitModule::OnFocusChanged, EBusTopicNeed::Optional );
    Subscribe( Topics::Input::CaptureChanged, this, &FEngineOrbitModule::OnCaptureChanged, EBusTopicNeed::Optional );
    Subscribe( Topics::Window::Extent, this, &FEngineOrbitModule::OnWindowExtent, EBusTopicNeed::Optional );
    Subscribe( Topics::Frame::Update, this, &FEngineOrbitModule::OnFrameUpdate, EBusTopicNeed::Optional );
    return {};
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnStopImpl () noexcept
{
    /**
     * INFO: Cameras of still-live worlds are destroyed first, leases second: no forwarding
     *       handler may reach a controller once its world storage starts being released.
     */
    /**
     * INFO: Ids are collected and re-found per destroy, looping until the map is stable-empty:
     *       teardown hooks may drain or erase entries reentrantly (invalidating any held
     *       iterator) and may even create instances reentrantly: those must be destroyed on
     *       the next pass, never dropped by the final clear with a live camera.
     */
    while ( not Instances.empty() )
    {
        TVector<FOrbitId> InstanceIds;
        Algo::ForEach( Instances, [&InstanceIds] ( const TMap<FOrbitId, FOrbitInstance>::value_type &InEntry ) noexcept
        {
            InstanceIds.push_back( InEntry.first );
        } );
        Algo::ForEach( InstanceIds, [this] ( const FOrbitId InId ) noexcept
        {
            const auto Found = Instances.find( InId );
            if ( Found != Instances.end() )
            {
                DestroyInstanceCamera( Found->second );
                const auto Again = Instances.find( InId );
                if ( Again != Instances.end() )
                {
                    Instances.erase( Again );
                }
            }
        } );
    }
    Instances.clear();
    bDragging = false;
    bCaptured = false;
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<Lumen::FOrbitHandle>
Lumen::Runtime::FEngineOrbitModule::OnCreate ( const FBusRequestContext &, const FOrbitDesc &InDesc ) noexcept
{
    DrainReleasedInstances();

    /**
     * INFO: Descriptor validation names the offending field; the camera-state defaults come
     *       from FOrbitCameraState itself, so only authored extremes can fail here.
     */
    const FOrbitCameraState &State = InDesc.InitialState;
    const Bool bStateFinite        = Maths::IsFinite( State.Yaw ) and Maths::IsFinite( State.Pitch ) and
                                     Maths::IsFinite( State.Distance ) and Maths::IsFinite( State.Target.X ) and
                                     Maths::IsFinite( State.Target.Y ) and Maths::IsFinite( State.Target.Z );
    if ( not bStateFinite or State.Distance <= 0.0F ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               "Orbit initial state must be finite with a positive distance." );
    }
    if ( not Maths::IsFinite( InDesc.FieldOfViewDegrees ) or InDesc.FieldOfViewDegrees <= 0.0F or
         InDesc.FieldOfViewDegrees >= 180.0F ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               "Orbit field of view must be finite and inside (0, 180) degrees." );
    }
    if ( not Maths::IsFinite( InDesc.NearPlane ) or not Maths::IsFinite( InDesc.FarPlane ) or InDesc.NearPlane <= 0.0F or
         InDesc.FarPlane <= InDesc.NearPlane ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               "Orbit planes must be finite with 0 < near < far." );
    }

    /**
     * INFO: Retain the descriptor lease locally first: it keeps the world and journal storage
     *       alive for the whole creation, and the pointers are taken from that retained lease. A
     *       validity check raced against a raw world or journal access would be unsafe: both return
     *       nullptr once closure is requested, so a concurrent close between the check and the
     *       calls would turn the dereferences below into null dereferences. Closure requested
     *       after the check is still safe: the retained lease keeps the storage valid and
     *       HasLiveWorld() stops all forwarding from then on.
     */
    const TSharedPtr<Internal::FWorldLease> Lease = InDesc.World.GetLease();
    if ( not Lease.IsValid() or Lease->IsCloseRequested() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               "Orbit.Create requires a valid world handle." );
    }

    const FOrbitId Id{ NextOrbitId++ };
    TSharedRef<Internal::FOrbitLeaseState> LeaseState = MakeShared<Internal::FOrbitLeaseState>();
    LeaseState->Id                                    = Id;
    LeaseState->RetainPublicLease();

    FOrbitControllerDesc ControllerDesc;
    ControllerDesc.InitialState       = InDesc.InitialState;
    ControllerDesc.FieldOfViewDegrees = InDesc.FieldOfViewDegrees;
    ControllerDesc.NearPlane          = InDesc.NearPlane;
    ControllerDesc.FarPlane           = InDesc.FarPlane;

    FOrbitInstance Instance;
    Instance.LeaseState = LeaseState;
    Instance.WorldLease = Lease;
    LUMEN_TRY( Instance.Orbit.Initialize( Lease->World, Lease->Journal, Aspect, ControllerDesc ) );
    Instance.AppliedAspect = Aspect;
    Instances.emplace( Id, std::move( Instance ) );
    return FOrbitHandle( LeaseState );
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnReset ( const FOrbitResetRequest &InRequest ) noexcept
{
    DrainReleasedInstances();

    const auto Found = Instances.find( InRequest.Target.Id );
    if ( Found == Instances.end() )
    {
        /**
         * INFO: A stale ref (released or never created) is a documented no-op for a command:
         *       nothing answers, nothing logged above discard level.
         */
        LUMEN_LOG_VERBOSE( LogRuntimeOrbit, "Orbit reset for stale id {} ignored.", InRequest.Target.Id.GetValue() );
        return;
    }
    if ( not HasLiveWorld( Found->second ) ) [[unlikely]]
    {
        LUMEN_LOG_VERBOSE( LogRuntimeOrbit, "Orbit reset for id {} ignored: its world is closed.",
                           InRequest.Target.Id.GetValue() );
        return;
    }
    LUMEN_LOG_DISCARD( LogRuntimeOrbit, Found->second.Orbit.Reset(), "Orbit reset journal append rejected" );
}

/* */

Lumen::Bool Lumen::Runtime::FEngineOrbitModule::HasLiveWorld ( const FOrbitInstance &InInstance ) const noexcept
{
    /**
     * INFO: Owner closure unschedules the world. The retained lease keeps its storage valid, but
     *       journal appends would go nowhere, so forwarding treats it as closed.
     */
    return InInstance.WorldLease.IsValid() and not InInstance.WorldLease->IsCloseRequested();
}

/* */

void Lumen::Runtime::FEngineOrbitModule::DrainReleasedInstances () noexcept
{
    /**
     * INFO: Collected first, erased second: destroying a camera runs world teardown hooks that
     *       must not observe a half-erased instance map.
     */
    TVector<FOrbitId> Released;
    Algo::ForEach( Instances, [&Released] ( const TMap<FOrbitId, FOrbitInstance>::value_type &InEntry ) noexcept
    {
        if ( InEntry.second.LeaseState.IsValid() and InEntry.second.LeaseState->IsReleased() )
        {
            Released.push_back( InEntry.first );
        }
    } );
    Algo::ForEach( Released, [this] ( const FOrbitId InId ) noexcept
    {
        const auto Found = Instances.find( InId );
        if ( Found != Instances.end() )
        {
            DestroyInstanceCamera( Found->second );

            /**
             * INFO: Re-found after the destroy: teardown hooks may have drained or erased this
             *       entry reentrantly, invalidating the pre-destroy iterator.
             */
            const auto Again = Instances.find( InId );
            if ( Again != Instances.end() )
            {
                Instances.erase( Again );
            }
        }
    } );
}

/* */

void Lumen::Runtime::FEngineOrbitModule::DestroyInstanceCamera ( FOrbitInstance &InOutInstance ) noexcept
{
    /**
     * INFO: Only a live world can still accept the destroy; a closed world's camera dies with
     *       its storage when the last lease drops.
     */
    if ( HasLiveWorld( InOutInstance ) )
    {
        InOutInstance.Orbit.Shutdown();
    }
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnMouseDown ( const FInputMouseDown &InEvent ) noexcept
{
    DrainReleasedInstances();

    /**
     * INFO: A press taken before any instance exists must not latch drag state: it would fire
     *       on the first move after a later creation. Only a press over a live instance drags.
     */
    if ( InEvent.Button == EMouseButton::Left and not bCaptured )
    {
        bDragging = Algo::AnyOf( Instances, [this] ( const TMap<FOrbitId, FOrbitInstance>::value_type &InEntry ) noexcept -> Bool
        {
            return HasLiveWorld( InEntry.second );
        } );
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
    if ( not bDragging ) [[unlikely]]
    {
        return;
    }
    DrainReleasedInstances();

    /**
     * INFO: Sensitivity is consumer policy: the provider published raw deltas, this module
     *       scales them by the configured mouse sensitivity before the controllers see them.
     *       Every live instance broadcasts the same drag.
     */
    const Float32 Sensitivity = Config.InputConfig.MouseSensitivity;
    const Float32 DeltaX      = static_cast<Float32>( InEvent.DeltaX ) * Sensitivity;
    const Float32 DeltaY      = static_cast<Float32>( InEvent.DeltaY ) * Sensitivity;
    Algo::ForEach( Instances, [this, DeltaX, DeltaY] ( TMap<FOrbitId, FOrbitInstance>::value_type &InEntry ) noexcept
    {
        if ( HasLiveWorld( InEntry.second ) )
        {
            LUMEN_LOG_DISCARD( LogRuntimeOrbit, InEntry.second.Orbit.Drag( DeltaX, DeltaY ),
                               "Orbit drag journal append rejected" );
        }
    } );
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnMouseWheel ( const FInputMouseWheel &InEvent ) noexcept
{
    DrainReleasedInstances();
    if ( bCaptured )
    {
        return;
    }

    /**
     * INFO: Wheel deltas are discrete zoom steps and are intentionally not scaled by mouse
     *       sensitivity, which applies to pointer motion only.
     */
    const Float32 Delta = static_cast<Float32>( InEvent.Delta );
    Algo::ForEach( Instances, [this, Delta] ( TMap<FOrbitId, FOrbitInstance>::value_type &InEntry ) noexcept
    {
        if ( HasLiveWorld( InEntry.second ) )
        {
            LUMEN_LOG_DISCARD( LogRuntimeOrbit, InEntry.second.Orbit.Zoom( Delta ), "Orbit zoom journal append rejected" );
        }
    } );
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnFocusChanged ( const FInputFocusChanged &InEvent ) noexcept
{
    if ( not InEvent.bFocused )
    {
        bDragging = false;
    }
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnCaptureChanged ( const FInputCaptureState &InState ) noexcept
{
    bCaptured = InState.bCaptured;
    if ( bCaptured )
    {
        bDragging = false;
    }
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnWindowExtent ( const FRenderExtent3D &InExtent ) noexcept
{
    if ( not InExtent.IsValid() )
    {
        return;
    }

    Aspect = static_cast<Float32>( InExtent.Width ) / static_cast<Float32>( InExtent.Height );
    DrainReleasedInstances();
    ApplyPendingAspects();
}

/* */

void Lumen::Runtime::FEngineOrbitModule::OnFrameUpdate ( const FBusFrameTick & ) noexcept
{
    /**
     * INFO: Guaranteed retry cadence for aspects a transient journal failure left unapplied:
     *       extent publications only fire on real resizes, so an unchanged window would never
     *       re-drive the commit. Instances already at the desired aspect cost one compare.
     */
    DrainReleasedInstances();
    ApplyPendingAspects();
}

/* */

void Lumen::Runtime::FEngineOrbitModule::ApplyPendingAspects () noexcept
{
    /**
     * INFO: Aspect is committed per instance only once its resize journal append succeeds.
     *       Before any creation the extent only records the aspect new cameras start with.
     */
    Algo::ForEach( Instances, [this] ( TMap<FOrbitId, FOrbitInstance>::value_type &InEntry ) noexcept
    {
        FOrbitInstance &Instance = InEntry.second;
        if ( Instance.AppliedAspect == Aspect or not HasLiveWorld( Instance ) )
        {
            return;
        }
        const TExpected<void, EWorldIngressError> Resized = Instance.Orbit.Resize( Aspect );
        LUMEN_LOG_DISCARD( LogRuntimeOrbit, Resized, "Orbit resize journal append rejected" );
        if ( Resized )
        {
            Instance.AppliedAspect = Aspect;
        }
    } );
}
