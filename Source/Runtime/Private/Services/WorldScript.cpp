/**
 * @file WorldScript.cpp
 * @brief What a script can do with a world and its actors.
 */

#include <Actors/ActorType.hpp>

#include <Engine/Modules/EngineWorldLease.hpp>

#include <Services/WorldService.hpp>

#include <Meta/Reflection.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

[[nodiscard]] Lumen::Script::FScriptError MakeWorldError ( const Lumen::Script::EScriptErrorCode InCode,
                                                           Lumen::FString InMessage ) noexcept
{
    return Lumen::Script::FScriptError{ .Code = InCode, .Message = std::move( InMessage ) };
}

/* */

/** @brief "A, B, C", or "none". */
void AppendName ( Lumen::FString &InOutList, const Lumen::FStringView InName ) noexcept
{
    if ( not InOutList.empty() )
    {
        InOutList += ", ";
    }
    InOutList += InName;
}

} // namespace

/**
 * Public
 */

Lumen::Script::TScriptResult<void> Lumen::FScriptActor::Post ( const FString &InMessage,
                                                               const Script::FValue &InPayload ) const noexcept
{
    FString Listed;
    for ( const FActorMessageBinding &Binding : Messages )
    {
        if ( not EqualsIgnoreCase( Binding.Name, InMessage ) )
        {
            AppendName( Listed, Binding.Name );
            continue;
        }
        if ( Binding.Post == nullptr )
        {
            return MakeUnexpected( MakeWorldError( Script::EScriptErrorCode::TypeMismatch,
                                                   std::format( "message '{}' is native-only", Binding.Name ) ) );
        }
        Script::FCallArena Arena;
        return Binding.Post( World, Id, InPayload, Arena );
    }
    return MakeUnexpected( MakeWorldError( Script::EScriptErrorCode::UnknownName,
                                           std::format( "'{}' is not a message of this actor (messages: {})", InMessage,
                                                        Listed.empty() ? FString( "none" ) : Listed ) ) );
}

/* */

Lumen::Bool Lumen::FScriptActor::IsValid () const noexcept
{
    return World.IsValid() and Id != InvalidActorId;
}

/* */

Lumen::UInt64 Lumen::FScriptActor::GetId () const noexcept
{
    return Id;
}

/* */

Lumen::UInt64 Lumen::FScriptActor::GetWorldId () const noexcept
{
    return World.GetWorldId();
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue> Lumen::FScriptWorld::Spawn ( const FString &InType,
                                                                                 const Script::FValue &InOptions ) noexcept
{
    if ( not Owner or not Owner->IsValid() )
    {
        return MakeUnexpected( MakeWorldError( Script::EScriptErrorCode::Unavailable,
                                               "Spawn needs a live world owned by the script (World.Create)" ) );
    }

    /**
     * INFO: Held across the spawn: OnSpawn may close this world.
     */
    const TSharedPtr<Runtime::Internal::FWorldLease> Lease                = Owner->Lease;
    Runtime::TOwnedRegistry<const Runtime::Internal::FActorType *> &Types = Lease->ActorTypes->Types;

    const Runtime::Internal::FActorType *const *const Found = Types.Find( InType );
    if ( Found == nullptr )
    {
        FString Listed;
        Types.ForEach( [&Listed] ( const FStringView InName, const Runtime::Internal::FActorType * ) noexcept
        {
            AppendName( Listed, InName );
        } );
        return MakeUnexpected( MakeWorldError( Script::EScriptErrorCode::UnknownName,
                                               std::format( "unknown actor type '{}' (types: {})", InType, Listed ) ) );
    }
    const Runtime::Internal::FActorType &Type = **Found;

    Script::FValue Descriptor = Script::FValue::MakeObject();
    Script::FValue Arguments  = Script::FValue::MakeNull();
    if ( InOptions.Kind == Parser::EValueKind::Object )
    {
        for ( USize Index = 0ULL; Index < InOptions.Keys.size(); ++Index )
        {
            if ( EqualsIgnoreCase( InOptions.Keys[Index], "Arguments" ) )
            {
                Arguments = InOptions.Items[Index];
            }
            else
            {
                Descriptor.Append( InOptions.Keys[Index], InOptions.Items[Index] );
            }
        }
    }
    else if ( InOptions.Kind != Parser::EValueKind::Null )
    {
        return MakeUnexpected( MakeWorldError( Script::EScriptErrorCode::TypeMismatch, "spawn options must be an object" ) );
    }

    Script::FCallArena Arena;
    LUMEN_EXPECT( Desc, Script::FromValue<FSpawnDesc>( Descriptor, Arena, "Options" ) );
    LUMEN_EXPECT( Spawned, Type.Spawn( *Owner, Desc, Arguments, Arena ) );

    return Script::MakeObjectValue( FScriptActor{
        .World          = Handle,
        .Id             = Spawned,
        .ActorTypeToken = Type.TypeToken,
        .Messages       = Type.Messages(),
    } );
}

/* */

Lumen::Script::TScriptResult<void> Lumen::FScriptWorld::AttachMesh ( const FScriptActor &InActor,
                                                                     const FMeshAttachment &InMesh ) noexcept
{
    LUMEN_TRY( CheckControl( InActor ) );
    if ( const TExpected<void, EWorldRenderContentError> Attached = Owner->AttachMesh( InActor.Id, InMesh ); not Attached )
    {
        return MakeUnexpected( MakeWorldError( Script::EScriptErrorCode::Rejected,
                                               std::format( "attach refused: {}", Meta::EnumName( Attached.Error() ) ) ) );
    }
    return {};
}

/* */

Lumen::Script::TScriptResult<void> Lumen::FScriptWorld::DetachMesh ( const FScriptActor &InActor ) noexcept
{
    LUMEN_TRY( CheckControl( InActor ) );
    if ( const TExpected<void, EWorldRenderContentError> Detached = Owner->DetachMesh( InActor.Id ); not Detached )
    {
        return MakeUnexpected( MakeWorldError( Script::EScriptErrorCode::Rejected,
                                               std::format( "detach refused: {}", Meta::EnumName( Detached.Error() ) ) ) );
    }
    return {};
}

/* */

Lumen::Bool Lumen::FScriptWorld::IsValid () const noexcept
{
    return Owner ? Owner->IsValid() : Handle.IsValid();
}

/* */

Lumen::UInt64 Lumen::FScriptWorld::GetWorldId () const noexcept
{
    return Handle.GetWorldId();
}

/* */

void Lumen::FScriptWorld::Close () noexcept
{
    if ( Owner )
    {
        Owner->Reset();
    }
}

/**
 * Private
 */

Lumen::Script::TScriptResult<void> Lumen::FScriptWorld::CheckControl ( const FScriptActor &InActor ) const noexcept
{
    if ( not Owner or not Owner->IsValid() )
    {
        return MakeUnexpected( MakeWorldError( Script::EScriptErrorCode::Unavailable,
                                               "this needs a live world owned by the script (World.Create)" ) );
    }
    if ( InActor.GetWorldId() != Owner->GetWorldId() )
    {
        return MakeUnexpected(
            MakeWorldError( Script::EScriptErrorCode::InvalidArguments, "this actor belongs to another world" ) );
    }
    return {};
}
