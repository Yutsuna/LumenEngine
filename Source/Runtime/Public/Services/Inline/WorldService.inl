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
Lumen::TExpected<Lumen::TActorRef<TActorType>, Lumen::EActorSpawnError>
Lumen::FWorldControl::Spawn ( const FSpawnDesc &InDesc, Args &&...InArgs ) const noexcept
{
    /**
     * INFO: Retain the lease for the call duration: the spawn runs the actor's OnSpawn, which may
     *       reset the world's owner and whoever holds this control.
     */
    const FWorldControl Retained = *this;
    FWorld *const World          = Retained.GetOpenWorld();
    if ( World == nullptr ) [[unlikely]]
    {
        return Lumen::MakeUnexpected( EActorSpawnError::WorldClosed );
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
            return Lumen::MakeUnexpected( EActorSpawnError::InvalidSpawnDesc );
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
            return Lumen::MakeUnexpected( EActorSpawnError::InvalidSpawnDesc );
        }
    }
    if ( InDesc.Mesh )
    {
        if ( not InDesc.Mesh->Geometry.IsValid() ) [[unlikely]]
        {
            return Lumen::MakeUnexpected( EActorSpawnError::InvalidSpawnDesc );
        }
        if ( World->GetAttachedMeshCount() >= World->GetMeshAttachmentCapacity() ) [[unlikely]]
        {
            return Lumen::MakeUnexpected( EActorSpawnError::MeshCapacityExceeded );
        }
    }

    TActorRef<TActorType> Ref;
    if constexpr ( bSpatial )
    {
        LUMEN_EXPECT( Spawned, World->SpawnSpatialActor<TActorType>( InDesc.Transform, std::forward<Args>( InArgs )... ) );
        Ref = TActorRef<TActorType>{ FWorldHandle{ Retained }, Spawned->GetId() };
    }
    else
    {
        LUMEN_EXPECT( Spawned, World->SpawnActor<TActorType>( std::forward<Args>( InArgs )... ) );
        Ref = TActorRef<TActorType>{ FWorldHandle{ Retained }, Spawned->GetId() };
    }

    if ( InDesc.Mesh )
    {
        const TExpected<void, EWorldRenderContentError> Attached = Retained.AttachMesh( Ref.GetId(), *InDesc.Mesh );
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
                Retained.RecordPendingDestroy( Ref.GetId() );
            }
            return Lumen::MakeUnexpected( ConvertError( Internal::TErrorTag<EActorSpawnError>{}, Attached.Error() ) );
        }
    }
    Retained.RecordSpawn( Ref.GetId() );
    return Ref;
}

/* */

template <typename TActorType, typename... Args>
Lumen::TExpected<Lumen::TActorRef<TActorType>, Lumen::EActorSpawnError> Lumen::FWorldOwner::Spawn ( const FSpawnDesc &InDesc,
                                                                                                    Args &&...InArgs ) noexcept
{
    return static_cast<FWorldControl>( *this ).Spawn<TActorType>( InDesc, std::forward<Args>( InArgs )... );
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

inline Lumen::Script::FScriptError Lumen::ConvertError ( Internal::TErrorTag<Script::FScriptError> LUMEN_UNUSED InTag,
                                                         const EWorldPostError InError ) noexcept
{
    switch ( InError )
    {
    case EWorldPostError::InvalidHandle:
        return { .Code = Script::EScriptErrorCode::Unavailable, .Message = "World post failed: invalid world handle." };
    case EWorldPostError::WorldClosed:
        return { .Code = Script::EScriptErrorCode::Unavailable, .Message = "World post failed: world is closed." };
    case EWorldPostError::CapacityExceeded:
        return { .Code = Script::EScriptErrorCode::BudgetExceeded, .Message = "World post failed: journal capacity exceeded." };
    case EWorldPostError::FrameOrderViolation:
        return { .Code = Script::EScriptErrorCode::Rejected, .Message = "World post failed: frame order violation." };
    }
    return { .Code = Script::EScriptErrorCode::Rejected, .Message = "World post failed: unknown error." };
}

/* */

namespace
{

template <typename TMessage>
[[nodiscard]] Lumen::Script::TScriptResult<void> PostScriptMessage ( const Lumen::FWorldHandle &InWorld,
                                                                     const Lumen::FActorId InTarget,
                                                                     const Lumen::Script::FValue &InPayload,
                                                                     Lumen::Script::FCallArena &InArena ) noexcept
{
    LUMEN_EXPECT( Payload, ReadPayload<TMessage>( InPayload, InArena ) );
    LUMEN_TRY( InWorld.Post( InTarget, Lumen::FMessage::Make<TMessage>( Lumen::InvalidActorId, Payload ) ) );
    return {};
}

/* */

template <typename TMessage> [[nodiscard]] consteval Lumen::FActorMessageBinding MakeMessageBinding () noexcept
{
    Lumen::FActorMessageBinding Binding{ .Name = TMessage::MessageSchema.Name };
    if constexpr ( CScriptPayload<TMessage> )
    {
        Binding.Post = &PostScriptMessage<TMessage>;
    }
    return Binding;
}

/* */

template <typename TList> struct TActorMessageTable;

template <typename... TMessages> struct TActorMessageTable<Lumen::TMessageList<TMessages...>>
{
    static constexpr Lumen::TArray<Lumen::FActorMessageBinding, sizeof...( TMessages )> Value{
        MakeMessageBinding<TMessages>()... };
};

} // namespace

/* */

template <typename TActorType> Lumen::TSpan<const Lumen::FActorMessageBinding> Lumen::GetActorMessageBindings () noexcept
{
    return TActorMessageTable<typename TActorType::Messages>::Value;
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
Lumen::Parser::TParserBinding<Lumen::FWorldControl>::Serialize ( const Lumen::FWorldControl &InValue )
{
    if ( not InValue.IsValid() )
    {
        return FParserValue::MakeNull();
    }
    return Script::MakeObjectValue( Lumen::FScriptWorld{ .Control = InValue, .Handle = InValue } );
}

/* */

inline Lumen::Parser::TParseResult<void> Lumen::Parser::TParserBinding<Lumen::FWorldControl>::Deserialize (
    const FParserValue &InNode, Lumen::FWorldControl &OutValue, const FStringView InPath, const FDeserializeOptions &InOptions )
{
    Lumen::FScriptWorld World;
    LUMEN_TRY( Internal::DeserializeValue( InNode, World, InPath, InOptions ) );
    if ( not World.Control.IsValid() )
    {
        return MakeTypeMismatchFailure( "this world cannot be controlled from here", InNode.Location, FString( InPath ) );
    }
    OutValue = std::move( World.Control );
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
    const Lumen::FWorldControl Control = InValue;
    return Script::MakeObjectValue( Lumen::FScriptWorld{
        .Owner   = MakeShared<Lumen::FWorldOwner>( std::move( InValue ) ),
        .Control = Control,
        .Handle  = Control,
    } );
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
