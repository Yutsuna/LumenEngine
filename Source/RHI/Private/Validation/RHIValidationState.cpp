/**
 * @file RHIValidationState.cpp
 * @brief Implements shared validation registries and subresource transitions.
 */

#include "RHIValidationState.hpp"
#include "Templates/Expected.hpp"

#include <HAL/LockGuard.hpp>

#include <Algo/Any.hpp>
#include <RHI/Validation/RHIValidation.hpp>

/**
 * Public
 */

Lumen::TSharedPtr<Lumen::RHI::FRHIValidationState>
Lumen::RHI::FRHIValidationState::Create ( const FRHIValidationDesc &InDesc ) noexcept
{
    return MakeShared<FRHIValidationState>( FRHIValidationReporter::Create( InDesc ) );
}

Lumen::RHI::FRHIValidationState::FRHIValidationState ( TSharedPtr<FRHIValidationReporter> InReporter ) noexcept
    : Reporter( std::move( InReporter ) )
{
    /* */
}

Lumen::RHI::FRHIValidationState::~FRHIValidationState () noexcept = default;

void Lumen::RHI::FRHIValidationState::Track ( IRHIObject &InObject, const ERHIValidationObjectKind InKind ) noexcept
{
    const HAL::TLockGuard<HAL::FPlatformSharedMutex> Lock( Mutex );
    const UInt64 Key = InObject.GetId().GetValue();
    if ( Objects.contains( Key ) )
    {
        return;
    }
    FEntry Entry;
    Entry.Object = UnwrapRHIObject( &InObject );
    Entry.Kind   = InKind;
    Objects.emplace( Key, std::move( Entry ) );
}

void Lumen::RHI::FRHIValidationState::TrackResource ( IRHIResource &InResource, const ERHIValidationObjectKind InKind ) noexcept
{
    const HAL::TLockGuard<HAL::FPlatformSharedMutex> Lock( Mutex );
    const UInt64 Key = InResource.GetId().GetValue();
    if ( Objects.contains( Key ) )
    {
        return;
    }
    FEntry Entry;
    Entry.Object = UnwrapRHIObject( &InResource );
    Entry.Kind   = InKind;
    if ( InKind == ERHIValidationObjectKind::Texture )
    {
        const IRHITexture &Texture = dynamic_cast<const IRHITexture &>( InResource );
        const USize Count          = static_cast<USize>( Texture.GetDesc().MipCount ) * Texture.GetDesc().LayerCount;
        Entry.States.assign( Count, InResource.GetInitialState() );
    }
    else
    {
        Entry.States.push_back( InResource.GetInitialState() );
    }
    Objects.emplace( Key, std::move( Entry ) );
}

void Lumen::RHI::FRHIValidationState::Untrack ( IRHIObject &InObject ) noexcept
{
    const IRHIObject *Unwrapped = UnwrapRHIObject( &InObject );
    const HAL::TLockGuard<HAL::FPlatformSharedMutex> Lock( Mutex );
    if ( FindEntry( Objects, Unwrapped ) != nullptr )
    {
        Objects.erase( Unwrapped->GetId().GetValue() );
    }
}

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIValidationState::ValidateObject ( const IRHIObject &InObject,
                                                                           const ERHIValidationObjectKind InKind ) const noexcept
{
    const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    return CheckObject( Objects, InObject, InKind );
}

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIValidationState::CheckObject ( const TMap<UInt64, FEntry> &InObjects,
                                                                        const IRHIObject &InObject,
                                                                        const ERHIValidationObjectKind InKind ) const noexcept
{
    const IRHIObject *Unwrapped = UnwrapRHIObject( &InObject );
    const FEntry *FoundEntry    = FindEntry( InObjects, Unwrapped );
    if ( FoundEntry == nullptr )
    {
        return Reporter->Reject( ERHIValidationMessageCode::ForeignObject, ERHIErrorCondition::Resource,
                                 "Object does not belong to this validation device", &InObject );
    }
    if ( FoundEntry->Kind != InKind )
    {
        return Reporter->Reject( ERHIValidationMessageCode::UnknownObject, ERHIErrorCondition::Resource,
                                 "Object category does not match the validated operation", &InObject );
    }
    return {};
}

Lumen::Bool Lumen::RHI::FRHIValidationState::Contains ( const IRHIObject &InObject ) const noexcept
{
    const IRHIObject *Unwrapped = UnwrapRHIObject( &InObject );

    const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );

    return FindEntry( Objects, Unwrapped ) != nullptr;
}

Lumen::USize Lumen::RHI::FRHIValidationState::GetLiveObjectCount () const noexcept
{
    const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    return Objects.size();
}

Lumen::TOptional<Lumen::RHI::ERHIResourceState>
Lumen::RHI::FRHIValidationState::GetResourceState ( const IRHIResource &InResource ) const noexcept
{
    const IRHIObject *Unwrapped = UnwrapRHIObject( &InResource );
    const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    const FEntry *FoundEntry = FindEntry( Objects, Unwrapped );

    if ( FoundEntry == nullptr or FoundEntry->States.empty() )
    {
        return {};
    }
    const ERHIResourceState State = FoundEntry->States.front();
    if ( Algo::AnyOf( FoundEntry->States, [State] ( const ERHIResourceState InCandidate ) noexcept -> Bool
    {
        return InCandidate != State;
    } ) )
    {
        return {};
    }
    return TOptional<ERHIResourceState>( State );
}

Lumen::TOptional<Lumen::RHI::ERHIResourceState> Lumen::RHI::FRHIValidationState::GetTextureState (
    const IRHITexture &InTexture, const UInt32 InMip, const UInt32 InLayer ) const noexcept
{
    const IRHIObject *Unwrapped = UnwrapRHIObject( &InTexture );
    const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
    const FEntry *FoundEntry    = FindEntry( Objects, Unwrapped );
    const FRHITextureDesc &Desc = InTexture.GetDesc();
    if ( FoundEntry == nullptr or FoundEntry->Kind != ERHIValidationObjectKind::Texture or InMip >= Desc.MipCount or
         InLayer >= Desc.LayerCount )
    {
        return {};
    }
    const USize Index = ( static_cast<USize>( InMip ) * Desc.LayerCount ) + InLayer;
    return TOptional<ERHIResourceState>( FoundEntry->States[Index] );
}

Lumen::RHI::FRHIExpected
Lumen::RHI::FRHIValidationState::ValidateTransition ( const IRHIResource &InResource,
                                                      const FEntry &InEntry,
                                                      const ERHIResourceState InBefore,
                                                      const ERHIResourceState InAfter,
                                                      const ERHIQueueType InSourceQueue,
                                                      const ERHIQueueType InDestinationQueue,
                                                      const ERHIQueueType InRecordingQueue ) const noexcept
{
    if ( not IsValidRHIResourceTransition( InBefore, InAfter ) or InAfter == ERHIResourceState::Undefined )
    {
        return Reporter->Reject( ERHIValidationMessageCode::InvalidResourceTransition, ERHIErrorCondition::Resource,
                                 "Resource transition has an invalid state pair", &InResource );
    }
    if ( InSourceQueue != InDestinationQueue and ( InEntry.OwnerQueue != InSourceQueue or InRecordingQueue != InSourceQueue ) )
    {
        return Reporter->Reject( ERHIValidationMessageCode::InvalidResourceTransition, ERHIErrorCondition::Synchronization,
                                 "Queue transfer originates from the wrong queue", &InResource );
    }
    if ( InSourceQueue == InDestinationQueue and InRecordingQueue != InSourceQueue )
    {
        return Reporter->Reject( ERHIValidationMessageCode::InvalidResourceTransition, ERHIErrorCondition::Synchronization,
                                 "Transition queue does not match the recording queue", &InResource );
    }
    return {};
}

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIValidationState::ValidateBufferIn ( TMap<UInt64, FEntry> &InObjects,
                                                                             const FRHIBufferTransition &InTransition,
                                                                             const ERHIQueueType InRecordingQueue,
                                                                             const Bool bApply ) const noexcept
{
    if ( not InTransition.Buffer )
    {
        return Reporter->Reject( ERHIValidationMessageCode::InvalidResourceTransition, ERHIErrorCondition::Resource,
                                 "Buffer transition has no resource" );
    }
    IRHIBuffer &Buffer = *UnwrapRHI( InTransition.Buffer.Get() );
    LUMEN_TRY_EXPECT_ERROR( CheckObject( InObjects, Buffer, ERHIValidationObjectKind::Buffer ) );
    FEntry *FoundEntry = FindEntry( InObjects, &Buffer );
    if ( FoundEntry == nullptr )
    {
        return Reporter->Reject( ERHIValidationMessageCode::ForeignObject, ERHIErrorCondition::Resource,
                                 "Object does not belong to this validation device", &Buffer );
    }
    FEntry &Entry = *FoundEntry;

    LUMEN_TRY_EXPECT_ERROR( ValidateTransition( Buffer, Entry, InTransition.Before, InTransition.After, InTransition.SourceQueue,
                                                InTransition.DestinationQueue, InRecordingQueue ) );

    if ( InTransition.Before != ERHIResourceState::Undefined and Entry.States.front() != InTransition.Before )
    {
        return Reporter->Reject( ERHIValidationMessageCode::InvalidResourceTransition, ERHIErrorCondition::Resource,
                                 "Buffer transition does not match its current state", &Buffer );
    }
    if ( bApply )
    {
        ApplyBuffer( InObjects, InTransition );
    }
    return {};
}

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIValidationState::ValidateTextureIn ( TMap<UInt64, FEntry> &InObjects,
                                                                              const FRHITextureTransition &InTransition,
                                                                              const ERHIQueueType InRecordingQueue,
                                                                              const Bool bApply ) const noexcept
{
    if ( not InTransition.Texture )
    {
        return Reporter->Reject( ERHIValidationMessageCode::InvalidResourceTransition, ERHIErrorCondition::Resource,
                                 "Texture transition has no resource" );
    }
    IRHITexture &Texture = *UnwrapRHI( InTransition.Texture.Get() );
    LUMEN_TRY_EXPECT_ERROR( CheckObject( InObjects, Texture, ERHIValidationObjectKind::Texture ) );
    const FRHITextureDesc &Desc = Texture.GetDesc();
    if ( not InTransition.Range.IsContainedIn( Desc.MipCount, Desc.LayerCount ) )
    {
        return Reporter->Reject( ERHIValidationMessageCode::InvalidResourceTransition, ERHIErrorCondition::Resource,
                                 "Texture transition range is out of bounds", &Texture );
    }
    FEntry *FoundEntry = FindEntry( InObjects, &Texture );
    if ( FoundEntry == nullptr )
    {
        return Reporter->Reject( ERHIValidationMessageCode::ForeignObject, ERHIErrorCondition::Resource,
                                 "Object does not belong to this validation device", &Texture );
    }
    FEntry &Entry = *FoundEntry;

    LUMEN_TRY_EXPECT_ERROR( ValidateTransition( Texture, Entry, InTransition.Before, InTransition.After, InTransition.SourceQueue,
                                                InTransition.DestinationQueue, InRecordingQueue ) );

    const USize Stride = static_cast<USize>( Desc.LayerCount );
    for ( UInt32 Mip = InTransition.Range.BaseMip; Mip < InTransition.Range.BaseMip + InTransition.Range.MipCount; ++Mip )
    {
        for ( UInt32 Layer = InTransition.Range.BaseLayer; Layer < InTransition.Range.BaseLayer + InTransition.Range.LayerCount;
              ++Layer )
        {
            const USize Index = ( static_cast<USize>( Mip ) * Stride ) + Layer;
            if ( InTransition.Before != ERHIResourceState::Undefined and Entry.States[Index] != InTransition.Before )
            {
                return Reporter->Reject( ERHIValidationMessageCode::InvalidResourceTransition, ERHIErrorCondition::Resource,
                                         "Texture transition does not match every selected subresource", &Texture );
            }
        }
    }
    if ( bApply )
    {
        ApplyTexture( InObjects, InTransition );
    }
    return {};
}

/** NOLINTNEXTLINE(readability-convert-member-functions-to-static) */
void Lumen::RHI::FRHIValidationState::ApplyBuffer ( TMap<UInt64, FEntry> &InObjects,
                                                    const FRHIBufferTransition &InTransition ) const noexcept
{
    if ( not InTransition.Buffer )
    {
        return;
    }

    const IRHIBuffer &Buffer = *UnwrapRHI( InTransition.Buffer.Get() );
    FEntry *FoundEntry       = FindEntry( InObjects, &Buffer );
    if ( FoundEntry != nullptr and not FoundEntry->States.empty() )
    {
        FoundEntry->States.front() = InTransition.After;
        FoundEntry->OwnerQueue     = InTransition.DestinationQueue;
    }
}

/** NOLINTNEXTLINE(readability-convert-member-functions-to-static) */
void Lumen::RHI::FRHIValidationState::ApplyTexture ( TMap<UInt64, FEntry> &InObjects,
                                                     const FRHITextureTransition &InTransition ) const noexcept
{
    if ( not InTransition.Texture )
    {
        return;
    }

    const IRHITexture &Texture = *UnwrapRHI( InTransition.Texture.Get() );
    FEntry *FoundEntry         = FindEntry( InObjects, &Texture );
    if ( FoundEntry == nullptr )
    {
        return;
    }

    FEntry &Entry      = *FoundEntry;
    const USize Stride = static_cast<USize>( Texture.GetDesc().LayerCount );
    for ( UInt32 Mip = InTransition.Range.BaseMip; Mip < InTransition.Range.BaseMip + InTransition.Range.MipCount; ++Mip )
    {
        for ( UInt32 Layer = InTransition.Range.BaseLayer; Layer < InTransition.Range.BaseLayer + InTransition.Range.LayerCount;
              ++Layer )
        {
            const USize Index = ( static_cast<USize>( Mip ) * Stride ) + Layer;
            if ( Index < Entry.States.size() )
            {
                Entry.States[Index] = InTransition.After;
            }
        }
    }
    Entry.OwnerQueue = InTransition.DestinationQueue;
}

Lumen::RHI::FRHIExpected
Lumen::RHI::FRHIValidationState::ValidateTransitions ( const TSpan<const FRHITransition> InTransitions,
                                                       const ERHIQueueType InRecordingQueue ) const noexcept
{
    TMap<UInt64, FEntry> Speculative;
    {
        const HAL::TSharedLock<HAL::FPlatformSharedMutex> Lock( Mutex );
        Speculative = Objects;
    }
    for ( const FRHITransition &Transition : InTransitions )
    {
        FRHIExpected Result{};
        const Bool bDispatched = VisitTransition( Transition,
                                                  [&] ( const FRHIBufferTransition &Buffer ) noexcept
        {
            Result = ValidateBufferIn( Speculative, Buffer, InRecordingQueue, true );
        }, [&] ( const FRHITextureTransition &Texture ) noexcept
        {
            Result = ValidateTextureIn( Speculative, Texture, InRecordingQueue, true );
        } );
        if ( not bDispatched )
        {
            return Reporter->Reject( ERHIValidationMessageCode::InvalidResourceTransition, ERHIErrorCondition::Resource,
                                     "Transition has no active payload" );
        }
        LUMEN_TRY_EXPECT_ERROR( Result );
    }
    return {};
}

void Lumen::RHI::FRHIValidationState::CommitTransitions ( const TSpan<const FRHITransition> InTransitions ) noexcept
{
    const HAL::TLockGuard<HAL::FPlatformSharedMutex> Lock( Mutex );
    for ( const FRHITransition &Transition : InTransitions )
    {
        VisitTransition( Transition,
                         [&] ( const FRHIBufferTransition &Buffer ) noexcept
        {
            ApplyBuffer( Objects, Buffer );
        }, [&] ( const FRHITextureTransition &Texture ) noexcept
        {
            ApplyTexture( Objects, Texture );
        } );
    }
}

void Lumen::RHI::FRHIValidationState::ReportLeaks () noexcept
{
    if ( not Reporter->GetDesc().IsEnabled( ERHIValidationFlags::ObjectLifetime ) )
    {
        return;
    }
    TVector<IRHIObject *> Leaked;
    {
        const HAL::TLockGuard<HAL::FPlatformSharedMutex> Lock( Mutex );
        if ( bLeakReported )
        {
            return;
        }
        bLeakReported = true;
        Leaked.reserve( Objects.size() );
        for ( const auto &Pair : Objects )
        {
            Leaked.push_back( Pair.second.Object );
        }
    }
    for ( IRHIObject *Object : Leaked )
    {
        Reporter->Report( ERHIValidationMessageCode::ObjectLeak, "RHI object remains live at validation shutdown", Object,
                          ERHIDebugSeverity::Warning );
    }
}

const Lumen::TSharedPtr<Lumen::RHI::FRHIValidationReporter> &Lumen::RHI::FRHIValidationState::GetReporter () const noexcept
{
    return Reporter;
}

/**
 * Private
 */

Lumen::RHI::FRHIValidationState::FEntry *
Lumen::RHI::FRHIValidationState::FindEntry ( TMap<UInt64, FEntry> &InObjects, const IRHIObject *InUnwrappedObject ) noexcept
{
    if ( InUnwrappedObject == nullptr )
    {
        return nullptr;
    }
    const auto Found = InObjects.find( InUnwrappedObject->GetId().GetValue() );
    return Found != InObjects.end() and Found->second.Object == InUnwrappedObject ? &Found->second : nullptr;
}

/* */

const Lumen::RHI::FRHIValidationState::FEntry *
Lumen::RHI::FRHIValidationState::FindEntry ( const TMap<UInt64, FEntry> &InObjects, const IRHIObject *InUnwrappedObject ) noexcept
{
    if ( InUnwrappedObject == nullptr )
    {
        return nullptr;
    }
    const auto Found = InObjects.find( InUnwrappedObject->GetId().GetValue() );
    return Found != InObjects.end() and Found->second.Object == InUnwrappedObject ? &Found->second : nullptr;
}
