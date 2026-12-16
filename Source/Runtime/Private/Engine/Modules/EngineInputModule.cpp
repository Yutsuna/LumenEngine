/**
 * @file EngineInputModule.cpp
 * @brief Input action registry and raw-key evaluation behind the Input service topics.
 */

#include <Engine/Modules/EngineInputModule.hpp>

#include <Algo/Any.hpp>
#include <Algo/Equal.hpp>
#include <Algo/ForEach.hpp>
#include <Templates/Pair.hpp>

#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>

LUMEN_LOG_DEFINE_CATEGORY( LogRuntimeInput, "RuntimeInput" );

/**
 * Private
 */

namespace
{

/**
 * INFO: Copies one borrowed binding span into owned storage, dropping the Unknown sentinel:
 *       descriptors may pad short sets, and Unknown is never a bindable key.
 */
void CopyBinding ( const Lumen::TSpan<const Lumen::EKeys::Type> InSpan, Lumen::TVector<Lumen::EKeys::Type> &InOutKeys ) noexcept
{
    InOutKeys.clear();
    Lumen::Algo::ForEach( InSpan,
                          [] ( const Lumen::EKeys::Type InKey ) noexcept -> Lumen::Bool
    {
        return InKey != Lumen::EKeys::Unknown;
    }, [&InOutKeys] ( const Lumen::EKeys::Type InKey ) noexcept
    {
        InOutKeys.push_back( InKey );
    } );
}

/* */

Lumen::FString FormatKeys ( const Lumen::TVector<Lumen::EKeys::Type> &InKeys ) noexcept
{
    Lumen::FString Formatted;
    Lumen::Bool bFirst = true;
    Lumen::Algo::ForEach( InKeys, [&Formatted, &bFirst] ( const Lumen::EKeys::Type InKey ) noexcept
    {
        if ( not bFirst )
        {
            Formatted += ", ";
        }
        bFirst                        = false;
        const Lumen::FStringView Name = Lumen::Meta::EnumName( InKey );
        Formatted.append( Name.data(), Name.size() );
    } );
    return Formatted;
}

/* */

Lumen::FString FormatAxisBindings ( const Lumen::TVector<Lumen::EKeys::Type> &InLeft,
                                    const Lumen::TVector<Lumen::EKeys::Type> &InRight,
                                    const Lumen::TVector<Lumen::EKeys::Type> &InUp,
                                    const Lumen::TVector<Lumen::EKeys::Type> &InDown ) noexcept
{
    Lumen::FString Formatted = "Left=[";
    Formatted += FormatKeys( InLeft );
    Formatted += "] Right=[";
    Formatted += FormatKeys( InRight );
    Formatted += "] Up=[";
    Formatted += FormatKeys( InUp );
    Formatted += "] Down=[";
    Formatted += FormatKeys( InDown );
    Formatted += "]";
    return Formatted;
}

/* */

Lumen::Runtime::TBusEventTopic<Lumen::FInputAxis2D> MakeAxisTopic ( const Lumen::FStringView InName ) noexcept
{
    return { .Name = InName, .Retention = Lumen::Runtime::EBusTopicRetention::Latest };
}

/* */

Lumen::Runtime::TBusEventTopic<Lumen::FInputButtonPressed> MakeButtonTopic ( const Lumen::FStringView InName ) noexcept
{
    return { .Name = InName };
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::FEngineInputModule::FEngineInputModule ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus, "Input" ), Config( InConfig )
{
    /* */
}

/* */

Lumen::Runtime::FEngineInputModule::~FEngineInputModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineInputModule::OnStartImpl () noexcept
{
    /**
     * INFO: Raw subscriptions are Optional: without the Application provider (headless) this
     *       module is still populated and registrations keep working, axes just stay neutral.
     */

    Advertise( Topics::Input::UnregisterOwner );
    Advertise( Topics::Input::ReleaseCapture );
    Advertise( Topics::Input::CaptureChanged, FInputCaptureState{} );
    Respond( Topics::Input::Capture, this, &FEngineInputModule::OnCapture );
    Subscribe( Topics::Input::ReleaseCapture, this, &FEngineInputModule::OnReleaseCapture );
    Respond( Topics::Input::RegisterAxis, this, &FEngineInputModule::OnRegisterAxis );
    Respond( Topics::Input::RegisterButton, this, &FEngineInputModule::OnRegisterButton );
    Subscribe( Topics::Input::UnregisterOwner, this, &FEngineInputModule::OnUnregisterOwner );
    Subscribe( Topics::Input::KeyDown, this, &FEngineInputModule::OnKeyDown, EBusTopicNeed::Optional );
    Subscribe( Topics::Input::KeyUp, this, &FEngineInputModule::OnKeyUp, EBusTopicNeed::Optional );
    return {};
}

/* */

void Lumen::Runtime::FEngineInputModule::OnStopImpl () noexcept
{
    /**
     * INFO: Retained axis values are withdrawn with the registry: Bus Detach alone would leave
     *       a stale (possibly non-neutral) replay behind for later subscribers.
     */
    Axes.ForEach( [this] ( const FStringView InName, const FAxisEntry & ) noexcept
    {
        Withdraw( MakeAxisTopic( InName ) );
    } );
    Withdraw( Topics::Input::CaptureChanged );
    Axes.Clear();
    Buttons.Clear();
    HeldKeys.clear();
    CaptureOwner.clear();
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineInputModule::OnRegisterAxis ( const FBusRequestContext &InContext,
                                                     const FInputAxis2DAction &InAction ) noexcept
{
    if ( InAction.Name.empty() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc, "Input axis action name must be non-empty." );
    }

    /**
     * INFO: Resolution before comparison: a configuration override replaces the descriptor
     *       bindings for every registrant of the name, so two modules then agree by construction.
     *       The stored entry is the resolved one; the descriptor spans die with the call.
     */
    TVector<EKeys::Type> ResolvedLeft;
    TVector<EKeys::Type> ResolvedRight;
    TVector<EKeys::Type> ResolvedUp;
    TVector<EKeys::Type> ResolvedDown;
    const FInputAxisBindingOverride *Override = nullptr;
    Algo::ForEach( Config.InputConfig.AxisOverrides,
                   [&InAction, &Override] ( const FInputAxisBindingOverride &InCandidate ) noexcept
    {
        if ( InCandidate.Name == InAction.Name )
        {
            Override = &InCandidate;
        }
    } );
    if ( Override != nullptr )
    {
        ResolvedLeft  = Override->Left;
        ResolvedRight = Override->Right;
        ResolvedUp    = Override->Up;
        ResolvedDown  = Override->Down;
    }
    else
    {
        CopyBinding( InAction.Left, ResolvedLeft );
        CopyBinding( InAction.Right, ResolvedRight );
        CopyBinding( InAction.Up, ResolvedUp );
        CopyBinding( InAction.Down, ResolvedDown );
    }

    FAxisEntry Candidate{ .Left  = std::move( ResolvedLeft ),
                          .Right = std::move( ResolvedRight ),
                          .Up    = std::move( ResolvedUp ),
                          .Down  = std::move( ResolvedDown ) };

    /**
     * INFO: The exact spelling is part of the contract: the name is also the bus topic, so a
     *       case-only variant would subscribe to a topic nobody publishes.
     */
    const auto Registered = Axes.Register(
        InAction.Name, InContext.Caller, std::move( Candidate ),
        [&InAction] ( const FStringView InStoredName, const FAxisEntry &InStored, const FAxisEntry &InNew ) noexcept -> Bool
    {
        return InStoredName == InAction.Name and Algo::Equal( InStored.Left, InNew.Left ) and
               Algo::Equal( InStored.Right, InNew.Right ) and Algo::Equal( InStored.Up, InNew.Up ) and
               Algo::Equal( InStored.Down, InNew.Down );
    } );
    if ( not Registered ) [[unlikely]]
    {
        /**
         * INFO: A refused candidate is never moved from, so it still describes the caller's bindings.
         */
        const FOwnedCollision &Collision = Registered.Error();
        const FAxisEntry &Stored         = *Axes.Find( Collision.Name );
        FString Message =
            std::format( "Input axis action '{}' already registered by '{}' with bindings {}; '{}' attempted to register '{}' "
                         "with bindings {}.",
                         Collision.Name, Collision.Owner, FormatAxisBindings( Stored.Left, Stored.Right, Stored.Up, Stored.Down ),
                         InContext.Caller, InAction.Name,
                         FormatAxisBindings( Candidate.Left, Candidate.Right, Candidate.Up, Candidate.Down ) );
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::WiringError, std::move( Message ) );
    }
    if ( not Registered->bCreated )
    {
        return {};
    }

    /**
     * INFO: Logged before any dispatch: publishing synchronously may run handlers that unregister
     *       this owner or stop this provider, destroying the entry.
     */
    LogResolvedAxis( InAction.Name, *Registered->Entry );

    /**
     * INFO: The neutral value is published at creation; the Latest retention replays it to every
     *       subscriber, including the one that triggered this registration moments ago.
     */
    Publish( MakeAxisTopic( InAction.Name ), FInputAxis2D{} );
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineInputModule::OnRegisterButton ( const FBusRequestContext &InContext,
                                                       const FInputButtonAction &InAction ) noexcept
{
    if ( InAction.Name.empty() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               "Input button action name must be non-empty." );
    }

    TVector<EKeys::Type> ResolvedKeys;
    const FInputButtonBindingOverride *Override = nullptr;
    Algo::ForEach( Config.InputConfig.ButtonOverrides,
                   [&InAction, &Override] ( const FInputButtonBindingOverride &InCandidate ) noexcept
    {
        if ( InCandidate.Name == InAction.Name )
        {
            Override = &InCandidate;
        }
    } );
    if ( Override != nullptr )
    {
        ResolvedKeys = Override->Keys;
    }
    else
    {
        CopyBinding( InAction.Keys, ResolvedKeys );
    }

    FButtonEntry Candidate{ .Keys = std::move( ResolvedKeys ) };
    const auto Registered = Buttons.Register(
        InAction.Name, InContext.Caller, std::move( Candidate ),
        [&InAction] ( const FStringView InStoredName, const FButtonEntry &InStored, const FButtonEntry &InNew ) noexcept -> Bool
    {
        return InStoredName == InAction.Name and Algo::Equal( InStored.Keys, InNew.Keys );
    } );
    if ( not Registered ) [[unlikely]]
    {
        const FOwnedCollision &Collision = Registered.Error();
        const FButtonEntry &Stored       = *Buttons.Find( Collision.Name );
        FString Message                  = std::format(
            "Input button action '{}' already registered by '{}' with keys {}; '{}' attempted to register '{}' with keys {}.",
            Collision.Name, Collision.Owner, FormatKeys( Stored.Keys ), InContext.Caller, InAction.Name,
            FormatKeys( Candidate.Keys ) );
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::WiringError, std::move( Message ) );
    }
    if ( Registered->bCreated )
    {
        LogResolvedButton( InAction.Name, *Registered->Entry );
    }
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineInputModule::OnCapture ( const FBusRequestContext &InContext,
                                                                                     const FInputCaptureRequest & ) noexcept
{
    if ( InContext.Caller.empty() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Update, ERuntimeErrorCode::InvalidDesc,
                               "Input.Capture requires a named calling module." );
    }
    if ( CaptureOwner == InContext.Caller )
    {
        return {};
    }
    if ( IsCaptured() ) [[unlikely]]
    {
        FString Message =
            std::format( "Input is already captured by '{}'; '{}' cannot capture it.", CaptureOwner, InContext.Caller );
        return RuntimeFailure( ERuntimeStage::Update, ERuntimeErrorCode::InvalidState, std::move( Message ) );
    }

    CaptureOwner = FString( InContext.Caller );
    Algo::ForEach( HeldKeys, [] ( FHeldKey &InHeld ) noexcept
    {
        InHeld.bLatched = true;
    } );
    RecomputeAxes();
    PublishCaptureState();
    return {};
}

/* */

void Lumen::Runtime::FEngineInputModule::OnReleaseCapture ( const FServiceOwnerRelease &InOwner ) noexcept
{
    if ( not IsCaptured() or CaptureOwner != InOwner.Owner )
    {
        return;
    }

    /**
     * INFO: Held keys stay latched: the axes are already neutral and remain so, no recompute.
     */
    CaptureOwner.clear();
    PublishCaptureState();
}

/* */

void Lumen::Runtime::FEngineInputModule::OnUnregisterOwner ( const FServiceOwnerRelease &InOwner ) noexcept
{
    /**
     * INFO: Entry destruction withdraws the retained axis value with it; a retained entry (other
     *       owners remain) keeps publishing untouched.
     */
    Axes.ReleaseOwner( InOwner.Owner, [this] ( const FStringView InName, const FAxisEntry & ) noexcept
    {
        Withdraw( MakeAxisTopic( InName ) );
    } );
    Buttons.ReleaseOwner( InOwner.Owner );
}

/* */

void Lumen::Runtime::FEngineInputModule::OnKeyDown ( const FInputKeyDown &InEvent ) noexcept
{
    if ( InEvent.bIsRepeated ) [[likely]]
    {
        return;
    }

    const Bool bNewEdge = not Algo::AnyOf( HeldKeys, [&InEvent] ( const FHeldKey &InHeld ) noexcept -> Bool
    {
        return InHeld.Key == InEvent.Key;
    } );
    if ( bNewEdge )
    {
        HeldKeys.push_back( FHeldKey{ .Key = InEvent.Key, .bLatched = IsCaptured() } );
    }
    RecomputeAxes();

    if ( not bNewEdge or IsCaptured() ) [[unlikely]]
    {
        return;
    }

    /**
     * INFO: Matching names are snapshotted before any publish: a handler may stop its module
     *       during dispatch, unregistering (and erasing) entries under the iteration.
     */
    TVector<FString> FiredNames;
    Buttons.ForEach( [&InEvent, &FiredNames] ( const FStringView InName, const FButtonEntry &InEntry ) noexcept
    {
        if ( Algo::AnyOf( InEntry.Keys, [&InEvent] ( const EKeys::Type InBound ) noexcept -> Bool
        {
            return InBound == InEvent.Key;
        } ) )
        {
            FiredNames.emplace_back( InName );
        }
    } );
    Algo::ForEach( FiredNames, [this] ( const FString &InName ) noexcept
    {
        /**
         * INFO: An earlier handler of this very press may have captured input.
         */
        if ( not IsCaptured() )
        {
            Publish( MakeButtonTopic( InName ), FInputButtonPressed{} );
        }
    } );
}

/* */

void Lumen::Runtime::FEngineInputModule::OnKeyUp ( const FInputKeyUp &InEvent ) noexcept
{
    for ( USize Index = 0ULL; Index < HeldKeys.size(); ++Index )
    {
        if ( HeldKeys[Index].Key == InEvent.Key )
        {
            HeldKeys.erase( HeldKeys.begin() + static_cast<ISize>( Index ) );
            break;
        }
    }
    RecomputeAxes();
}

/* */

Lumen::Bool Lumen::Runtime::FEngineInputModule::IsHeld ( const EKeys::Type InKey ) const noexcept
{
    return Algo::AnyOf( HeldKeys, [InKey] ( const FHeldKey &InHeld ) noexcept -> Bool
    {
        return InHeld.Key == InKey and not InHeld.bLatched;
    } );
}

/* */

Lumen::Bool Lumen::Runtime::FEngineInputModule::IsCaptured () const noexcept
{
    return not CaptureOwner.empty();
}

/* */

void Lumen::Runtime::FEngineInputModule::PublishCaptureState () noexcept
{
    /**
     * INFO: Built from the current state, so a handler that released during the axis
     *       publications is never followed by a stale "captured" state.
     */
    Publish( Topics::Input::CaptureChanged, FInputCaptureState{ .Owner = CaptureOwner, .bCaptured = IsCaptured() } );
}

/* */

void Lumen::Runtime::FEngineInputModule::RecomputeAxes () noexcept
{
    /**
     * INFO: Dirty (name, value) pairs are collected during the scan and published only after
     *       it ends: a handler may stop its module during dispatch, unregistering (and
     *       erasing) the very entry being published. The snapshot completes the state change
     *       that was already computed; entries are matched by owned name, never by reference.
     */
    TVector<TPair<FString, FInputAxis2D>> Dirty;
    Axes.ForEach( [this, &Dirty] ( const FStringView InName, FAxisEntry &InEntry ) noexcept
    {
        const auto DirectionHeld = [this] ( const TVector<EKeys::Type> &InDirection ) noexcept -> Bool
        {
            return Algo::AnyOf( InDirection, [this] ( const EKeys::Type InBound ) noexcept -> Bool
            {
                return IsHeld( InBound );
            } );
        };

        /**
         * INFO: Opposites cancel arithmetically and the diagonal is deliberately not normalized:
         *       components stay independent, exactly like the raw key state they derive from.
         */
        const FInputAxis2D Next{
            .X = static_cast<Float32>( DirectionHeld( InEntry.Right ) ? 1 : 0 ) -
                 static_cast<Float32>( DirectionHeld( InEntry.Left ) ? 1 : 0 ),
            .Y = static_cast<Float32>( DirectionHeld( InEntry.Up ) ? 1 : 0 ) -
                 static_cast<Float32>( DirectionHeld( InEntry.Down ) ? 1 : 0 ),
        };
        if ( Next == InEntry.Value )
        {
            return;
        }
        InEntry.Value = Next;
        Dirty.emplace_back( FString( InName ), Next );
    } );
    Algo::ForEach( Dirty, [this] ( const TPair<FString, FInputAxis2D> &InDirty ) noexcept
    {
        /**
         * INFO: Re-checked between publishes: an entry unregistered (or withdrawn by provider
         *       stop) by an earlier handler in this batch is not resurrected, and a value
         *       superseded by one (input captured mid-batch) is not replayed over the newer one.
         */
        const FAxisEntry *const Entry = Axes.Find( InDirty.first );
        if ( Entry != nullptr and Entry->Value == InDirty.second )
        {
            Publish( MakeAxisTopic( InDirty.first ), InDirty.second );
        }
    } );
}

/* */

void Lumen::Runtime::FEngineInputModule::LogResolvedAxis ( FStringView InName, const FAxisEntry &InEntry ) noexcept
{
    LUMEN_LOG_INFO( LogRuntimeInput, "Resolved axis action '{}' with bindings {}.", InName,
                    FormatAxisBindings( InEntry.Left, InEntry.Right, InEntry.Up, InEntry.Down ) );
}

/* */

void Lumen::Runtime::FEngineInputModule::LogResolvedButton ( FStringView InName, const FButtonEntry &InEntry ) noexcept
{
    LUMEN_LOG_INFO( LogRuntimeInput, "Resolved button action '{}' with keys {}.", InName, FormatKeys( InEntry.Keys ) );
}
