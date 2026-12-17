/**
 * @file WorldService.inl
 * @brief Template forwarding of the spatial spawn recipe on world owners and handles.
 */

#pragma once

#include <Engine/BusScriptCodec.hpp>
#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>

#include <Services/WorldService.hpp>

/**
 * Public
 */

template <typename TActorType, typename... Args>
Lumen::TExpected<Lumen::TActorRef<TActorType>, Lumen::EActorSpawnError> Lumen::FWorldOwner::Spawn ( const FSpawnDesc &InDesc,
                                                                                                    Args &&...InArgs ) noexcept
{
    if ( not IsValid() ) [[unlikely]]
    {
        return MakeUnexpected( EActorSpawnError::WorldClosed );
    }

    /**
     * INFO: Retain the lease for the call duration: the spawn runs the actor's OnSpawn, and a reentrant
     *       owner reset must not destroy the world mid-forward.
     */
    const TSharedPtr<Runtime::Internal::FWorldLease> RetainedLease = Lease;
    FWorld *const World                                            = GetWorldForSpawn();
    if ( World == nullptr ) [[unlikely]]
    {
        return MakeUnexpected( EActorSpawnError::WorldClosed );
    }
    LUMEN_ASSERT( not World->IsInParallelPhase() );

    /**
     * INFO: Descriptor validation runs before any mutation. A mesh needs a spatial actor (its proxy
     *       transform comes from the spatial registry) and a live geometry lease. The capacity check
     *       is a pre-check, not a reservation: a reentrant attach during OnSpawn can still take the
     *       last slot, in which case the rollback below is the guarantee.
     */
    constexpr Bool bSpatial = Concepts::CSpatialActor<TActorType>;
    if constexpr ( not bSpatial )
    {
        const Bool bHasMesh      = InDesc.Mesh.HasValue();
        const Bool bHasTransform = not( InDesc.Transform == Maths::FMat4x4f::Identity() );
        if ( bHasMesh or bHasTransform ) [[unlikely]]
        {
            return MakeUnexpected( EActorSpawnError::InvalidSpawnDesc );
        }
    }
    if constexpr ( bSpatial )
    {
        Bool bFinite = true;
        for ( UInt32 ColumnIndex = 0U; ColumnIndex < 4U; ++ColumnIndex )
        {
            for ( UInt32 ElementIndex = 0U; ElementIndex < 4U; ++ElementIndex )
            {
                bFinite = bFinite and Maths::IsFinite( InDesc.Transform[ColumnIndex].Data[ElementIndex] );
            }
        }
        if ( not bFinite ) [[unlikely]]
        {
            return MakeUnexpected( EActorSpawnError::InvalidSpawnDesc );
        }
    }
    if ( InDesc.Mesh )
    {
        if ( not InDesc.Mesh->Geometry.IsValid() ) [[unlikely]]
        {
            return MakeUnexpected( EActorSpawnError::InvalidSpawnDesc );
        }
        if ( World->GetAttachedMeshCount() >= World->GetMeshAttachmentCapacity() ) [[unlikely]]
        {
            return MakeUnexpected( EActorSpawnError::MeshCapacityExceeded );
        }
    }

    TActorRef<TActorType> Ref;
    if constexpr ( bSpatial )
    {
        LUMEN_EXPECT( Spawned, World->SpawnSpatialActor<TActorType>( InDesc.Transform, std::forward<Args>( InArgs )... ) );
        Ref = TActorRef<TActorType>{ FWorldHandle{ RetainedLease }, Spawned->GetId() };
    }
    else
    {
        LUMEN_EXPECT( Spawned, World->SpawnActor<TActorType>( std::forward<Args>( InArgs )... ) );
        Ref = TActorRef<TActorType>{ FWorldHandle{ RetainedLease }, Spawned->GetId() };
    }

    if ( InDesc.Mesh )
    {
        const TExpected<void, EWorldRenderContentError> Attached = AttachMeshInternal( RetainedLease, Ref.GetId(), *InDesc.Mesh );
        if ( not Attached ) [[unlikely]]
        {
            /**
             * INFO: Roll the spawn back so no actor survives unattached. The destroy can itself be
             *       refused (partition journal pressure): the refusal is logged terminally and the
             *       destroy is queued on the lease for the tick-end purge instead of leaking the actor.
             */
            if ( const TExpected<void, EActorDestroyError> Destroyed = World->DestroyActor( Ref.GetId() ); not Destroyed )
            {
                LUMEN_LOG_ERROR( LogActor,
                                 "Spawn of actor {} rolled back incompletely: destroy refused (error {}), "
                                 "attach error was {}.",
                                 Ref.GetId(), Lumen::Meta::EnumName( Destroyed.Error() ),
                                 Lumen::Meta::EnumName( Attached.Error() ) );
                RecordPendingDestroyInternal( RetainedLease, Ref.GetId() );
            }
            return MakeUnexpected( ConvertError( Internal::TErrorTag<EActorSpawnError>{}, Attached.Error() ) );
        }
    }
    return Ref;
}

/**
 * TActorRef
 */

template <typename TActorType>
Lumen::TActorRef<TActorType>::TActorRef ( FWorldHandle InWorld, const FActorId InId ) noexcept
    : World( std::move( InWorld ) ), Id( InId )
{
    /* */
}

/* */

template <typename TActorType>
template <Lumen::Concepts::CActorMessage TMessage>
    requires Lumen::Concepts::CMessageListed<TActorType, TMessage>
Lumen::TExpected<void, Lumen::EWorldPostError> Lumen::TActorRef<TActorType>::Post ( const TMessage &InMessage ) const noexcept
{
    return World.Post( Id, FMessage::Make<TMessage>( InvalidActorId, InMessage ) );
}

/* */

template <typename TActorType>
template <Lumen::Concepts::CActorMessage TMessage>
    requires Lumen::Concepts::CMessageListed<TActorType, TMessage>
void Lumen::TActorRef<TActorType>::Tell ( const TMessage &InMessage ) const noexcept
{
    if ( const TExpected<void, EWorldPostError> Result = Post<TMessage>( InMessage ); not Result ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogActor, "TActorRef::Tell to actor {} (type {}) rejected (error {}).", Id,
                         Internal::TActorTypeRegistry<TActorType>::ID, Lumen::Meta::EnumName( Result.Error() ) );
    }
}

/* */

template <typename TActorType> Lumen::Bool Lumen::TActorRef<TActorType>::IsValid () const noexcept
{
    return World.IsValid() and Id != InvalidActorId;
}

/* */

template <typename TActorType> Lumen::FActorId Lumen::TActorRef<TActorType>::GetId () const noexcept
{
    return Id;
}

/* */

template <typename TActorType> Lumen::UInt64 Lumen::TActorRef<TActorType>::GetWorldId () const noexcept
{
    return World.GetWorldId();
}

/* */

template <typename TActorType> Lumen::TActorRef<TActorType>::operator Bool () const noexcept
{
    return IsValid();
}

/* */

template <typename TActorType> const Lumen::FWorldHandle &Lumen::TActorRef<TActorType>::GetWorld () const noexcept
{
    return World;
}

/**
 * Actor messages by name
 */

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        template <typename TMessage>
         Script::TScriptResult<void> PostScriptMessage ( const FWorldHandle &InWorld,
                                                                      const FActorId InTarget,
                                                                      const Script::FValue &InPayload,
                                                                      Script::FCallArena &InArena ) noexcept
        {
            LUMEN_EXPECT( Payload, ReadPayload<TMessage>( InPayload, InArena ) );
            if ( const TExpected<void, EWorldPostError> Posted =
                     InWorld.Post( InTarget, FMessage::Make<TMessage>( InvalidActorId, Payload ) );
                 not Posted ) [[unlikely]]
            {
                return MakeUnexpected( Script::FScriptError{
                    .Code    = Script::EScriptErrorCode::Rejected,
                    .Message = std::format( "post refused: {}", Meta::EnumName( Posted.Error() ) ),
                } );
            }
            return {};
        }

        /* */

        template <typename TMessage>  consteval FActorMessageBinding MakeMessageBinding () noexcept
        {
            FActorMessageBinding Binding{ .Name = TMessage::MessageSchema.Name };
            if constexpr ( CScriptPayload<TMessage> )
            {
                Binding.Post = &PostScriptMessage<TMessage>;
            }
            return Binding;
        }

        /* */

        template <typename TList> struct TActorMessageTable;

        template <typename... TMessages> struct TActorMessageTable<TMessageList<TMessages...>>
        {
            static constexpr TArray<FActorMessageBinding, sizeof...( TMessages )> Value{ MakeMessageBinding<TMessages>()... };
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

/* */

template <typename TActorType> Lumen::TSpan<const Lumen::FActorMessageBinding> Lumen::GetActorMessageBindings () noexcept
{
    return Runtime::Internal::TActorMessageTable<typename TActorType::Messages>::Value;
}

/**
 * Bindings
 */

inline Lumen::Parser::FParserValue
Lumen::Parser::TParserBinding<Lumen::FWorldHandle>::Serialize ( const Lumen::FWorldHandle &InValue )
{
    if ( not InValue.IsValid() )
    {
        return FParserValue::MakeNull();
    }
    return Script::MakeObjectValue( Lumen::FScriptWorld{ .Handle = InValue } );
}

/* */

inline Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<Lumen::FWorldHandle>::Deserialize (
    const FParserValue &InNode, Lumen::FWorldHandle &OutValue, const FStringView InPath, const FDeserializeOptions &InOptions )
{
    Lumen::FScriptWorld World;
    LUMEN_TRY( Internal::DeserializeValue( InNode, World, InPath, InOptions ) );
    OutValue = std::move( World.Handle );
    return {};
}

/* */

inline Lumen::Parser::FParserValue
Lumen::Parser::TParserBinding<Lumen::FWorldOwner>::Serialize ( const Lumen::FWorldOwner &InValue )
{
    return Lumen::Parser::Serialize( static_cast<Lumen::FWorldHandle>( InValue ) );
}

/* */

inline Lumen::Parser::FParserValue Lumen::Parser::TParserBinding<Lumen::FWorldOwner>::Take ( Lumen::FWorldOwner &&InValue )
{
    const Lumen::FWorldHandle Handle = InValue;
    return Script::MakeObjectValue(
        Lumen::FScriptWorld{ .Owner = MakeShared<Lumen::FWorldOwner>( std::move( InValue ) ), .Handle = Handle } );
}

/* */

inline Lumen::Parser::TParseResult<void>
Lumen::Parser::TParserBinding<Lumen::FWorldOwner>::Deserialize ( const FParserValue &InNode,
                                                                 Lumen::FWorldOwner & /** OutValue */,
                                                                 const FStringView InPath,
                                                                 const FDeserializeOptions & /** InOptions */ )
{
    return MakeTypeMismatchFailure( "world ownership cannot be taken back from a script", InNode.Location, FString( InPath ) );
}

/* */

template <typename TActorType>
Lumen::Parser::FParserValue
Lumen::Parser::TParserBinding<Lumen::TActorRef<TActorType>>::Serialize ( const Lumen::TActorRef<TActorType> &InValue )
{
    return Script::MakeObjectValue( Lumen::FScriptActor{
        .World          = InValue.GetWorld(),
        .Id             = InValue.GetId(),
        .ActorTypeToken = FHash::TypeHash<TActorType>(),
        .Messages       = Lumen::GetActorMessageBindings<TActorType>(),
    } );
}

/* */

template <typename TActorType>
Lumen::Parser::TParseResult<void>
Lumen::Parser::TParserBinding<Lumen::TActorRef<TActorType>>::Deserialize ( const FParserValue &InNode,
                                                                           Lumen::TActorRef<TActorType> &OutValue,
                                                                           const FStringView InPath,
                                                                           const FDeserializeOptions &InOptions )
{
    Lumen::FScriptActor Actor;
    LUMEN_TRY( Internal::DeserializeValue( InNode, Actor, InPath, InOptions ) );
    if ( Actor.ActorTypeToken != FHash::TypeHash<TActorType>() )
    {
        return MakeTypeMismatchFailure( "this actor is of another type", InNode.Location, FString( InPath ) );
    }
    OutValue = Lumen::TActorRef<TActorType>{ std::move( Actor.World ), Actor.Id };
    return {};
}
