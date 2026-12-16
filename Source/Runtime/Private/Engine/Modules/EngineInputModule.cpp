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

void AddOwnerRef ( Lumen::TMap<Lumen::FString, Lumen::UInt32> &InOutRefs, const Lumen::FStringView InOwner ) noexcept
{
    const auto Found = InOutRefs.find( Lumen::FString( InOwner ) );
    if ( Found == InOutRefs.end() )
    {
        InOutRefs.emplace( Lumen::FString( InOwner ), 1U );
    }
    else
    {
        ++Found->second;
    }
}

/* */

Lumen::FString FirstOwnerName ( const Lumen::TMap<Lumen::FString, Lumen::UInt32> &InRefs ) noexcept
{
    for ( const auto &Entry : InRefs )
    {
        return Entry.first;
    }
    return Lumen::FString{};
}

/* */

Lumen::Runtime::TBusEventTopic<Lumen::FInputAxis2D> MakeAxisTopic ( const Lumen::FString &InName ) noexcept
{
    return { .Name = InName, .Retention = Lumen::Runtime::EBusTopicRetention::Latest };
}

/* */

Lumen::Runtime::TBusEventTopic<Lumen::FInputButtonPressed> MakeButtonTopic ( const Lumen::FString &InName ) noexcept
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
    Algo::ForEach( Axes, [this] ( const FAxisEntry &InEntry ) noexcept
    {
        Withdraw( MakeAxisTopic( InEntry.Name ) );
    } );
    Withdraw( Topics::Input::CaptureChanged );
    Axes.clear();
    Buttons.clear();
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

    for ( FAxisEntry &Entry : Axes )
    {
        if ( Entry.Name != InAction.Name )
        {
            continue;
        }

        const Bool bSameBindings = Algo::Equal( Entry.Left, ResolvedLeft ) and Algo::Equal( Entry.Right, ResolvedRight ) and
                                   Algo::Equal( Entry.Up, ResolvedUp ) and Algo::Equal( Entry.Down, ResolvedDown );
        if ( not bSameBindings ) [[unlikely]]
        {
            FString Message = "Input axis action '";
            Message += Entry.Name;
            Message += "' already registered by '";
            Message += FirstOwnerName( Entry.OwnerRefs );
            Message += "' with bindings ";
            Message += FormatAxisBindings( Entry.Left, Entry.Right, Entry.Up, Entry.Down );
            Message += "; '";
            Message += FString( InContext.Caller );
            Message += "' resolved different bindings ";
            Message += FormatAxisBindings( ResolvedLeft, ResolvedRight, ResolvedUp, ResolvedDown );
            Message += ". Use identical bindings or a configuration override for this name.";
            return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::WiringError, std::move( Message ) );
        }

        AddOwnerRef( Entry.OwnerRefs, InContext.Caller );
        return {};
    }

    FAxisEntry Entry;
    Entry.Name              = FString( InAction.Name );
    Entry.Left              = std::move( ResolvedLeft );
    Entry.Right             = std::move( ResolvedRight );
    Entry.Up                = std::move( ResolvedUp );
    Entry.Down              = std::move( ResolvedDown );
    const FString EntryName = Entry.Name;
    AddOwnerRef( Entry.OwnerRefs, InContext.Caller );

    /**
     * INFO: Logged from the local entry before any dispatch: publishing synchronously may run
     *       handlers that unregister this owner or stop this provider, invalidating Axes.
     */
    LogResolvedAxis( Entry );
    Axes.push_back( std::move( Entry ) );

    /**
     * INFO: The neutral value is published at creation; the Latest retention replays it to every
     *       subscriber, including the one that triggered this registration moments ago.
     */
    Publish( MakeAxisTopic( EntryName ), FInputAxis2D{} );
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

    for ( FButtonEntry &Entry : Buttons )
    {
        if ( Entry.Name != InAction.Name )
        {
            continue;
        }

        if ( not Algo::Equal( Entry.Keys, ResolvedKeys ) ) [[unlikely]]
        {
            FString Message = "Input button action '";
            Message += Entry.Name;
            Message += "' already registered by '";
            Message += FirstOwnerName( Entry.OwnerRefs );
            Message += "' with keys [";
            Message += FormatKeys( Entry.Keys );
            Message += "]; '";
            Message += FString( InContext.Caller );
            Message += "' resolved different keys [";
            Message += FormatKeys( ResolvedKeys );
            Message += "]. Use identical bindings or a configuration override for this name.";
            return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::WiringError, std::move( Message ) );
        }

        AddOwnerRef( Entry.OwnerRefs, InContext.Caller );
        return {};
    }

    FButtonEntry Entry;
    Entry.Name = FString( InAction.Name );
    Entry.Keys = std::move( ResolvedKeys );
    AddOwnerRef( Entry.OwnerRefs, InContext.Caller );
    LogResolvedButton( Entry );
    Buttons.push_back( std::move( Entry ) );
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
        FString Message = "Input is already captured by '";
        Message += CaptureOwner;
        Message += "'; '";
        Message += FString( InContext.Caller );
        Message += "' cannot capture it.";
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
    for ( USize Index = 0ULL; Index < Axes.size(); )
    {
        FAxisEntry &Entry = Axes[Index];
        Entry.OwnerRefs.erase( InOwner.Owner );
        if ( Entry.OwnerRefs.empty() )
        {
            Withdraw( MakeAxisTopic( Entry.Name ) );
            Axes.erase( Axes.begin() + static_cast<ISize>( Index ) );
        }
        else
        {
            ++Index;
        }
    }
    for ( USize Index = 0ULL; Index < Buttons.size(); )
    {
        FButtonEntry &Entry = Buttons[Index];
        Entry.OwnerRefs.erase( InOwner.Owner );
        if ( Entry.OwnerRefs.empty() )
        {
            Buttons.erase( Buttons.begin() + static_cast<ISize>( Index ) );
        }
        else
        {
            ++Index;
        }
    }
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
    Algo::ForEach( Buttons, [&InEvent, &FiredNames] ( const FButtonEntry &InEntry ) noexcept
    {
        if ( Algo::AnyOf( InEntry.Keys, [&InEvent] ( const EKeys::Type InBound ) noexcept -> Bool
        {
            return InBound == InEvent.Key;
        } ) )
        {
            FiredNames.push_back( InEntry.Name );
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
    Algo::ForEach( Axes, [this, &Dirty] ( FAxisEntry &InEntry ) noexcept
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
        Dirty.push_back( TPair<FString, FInputAxis2D>{ InEntry.Name, Next } );
    } );
    Algo::ForEach( Dirty, [this] ( const TPair<FString, FInputAxis2D> &InDirty ) noexcept
    {
        /**
         * INFO: Re-checked between publishes: an entry unregistered (or withdrawn by provider
         *       stop) by an earlier handler in this batch is not resurrected, and a value
         *       superseded by one (input captured mid-batch) is not replayed over the newer one.
         */
        const Bool bStillCurrent = Algo::AnyOf( Axes, [&InDirty] ( const FAxisEntry &InEntry ) noexcept -> Bool
        {
            return InEntry.Name == InDirty.first and InEntry.Value == InDirty.second;
        } );
        if ( bStillCurrent )
        {
            Publish( MakeAxisTopic( InDirty.first ), InDirty.second );
        }
    } );
}

/* */

void Lumen::Runtime::FEngineInputModule::LogResolvedAxis ( const FAxisEntry &InEntry ) noexcept
{
    LUMEN_LOG_DISPLAY( LogRuntimeInput, "Input action '{}' resolved: {}.", InEntry.Name,
                       FormatAxisBindings( InEntry.Left, InEntry.Right, InEntry.Up, InEntry.Down ) );
}

/* */

void Lumen::Runtime::FEngineInputModule::LogResolvedButton ( const FButtonEntry &InEntry ) noexcept
{
    FString Formatted = "Input action '";
    Formatted += InEntry.Name;
    Formatted += "' resolved: Keys=[";
    Formatted += FormatKeys( InEntry.Keys );
    Formatted += "].";
    LUMEN_LOG_DISPLAY( LogRuntimeInput, "{}", Formatted );
}
