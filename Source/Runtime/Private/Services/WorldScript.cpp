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
            AppendSeparated( Listed, Binding.Name, ", " );
            continue;
        }
        if ( Binding.Post == nullptr )
        {
            return Script::MakeScriptFailure( Script::EScriptErrorCode::TypeMismatch,
                                              std::format( "message '{}' is native-only", Binding.Name ) );
        }
        Script::FCallArena Arena;
        return Binding.Post( World, Id, InPayload, Arena );
    }
    return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                      std::format( "'{}' is not a message of this actor (messages: {})", InMessage,
                                                   Listed.empty() ? FString( "none" ) : Listed ) );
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
    LUMEN_TRY( CheckControl() );

    /**
     * INFO: Held across the spawn: OnSpawn may close this world.
     */
    const TSharedPtr<Runtime::Internal::FWorldLease> Lease                = Control.Lease;
    Runtime::TOwnedRegistry<const Runtime::Internal::FActorType *> &Types = Lease->ActorTypes->Types;

    const Runtime::Internal::FActorType *const *const Found = Types.Find( InType );
    if ( Found == nullptr )
    {
        FString Listed;
        Types.ForEach( [&Listed] ( const FStringView InName, const Runtime::Internal::FActorType * ) noexcept
        {
            AppendSeparated( Listed, InName, ", " );
        } );
        return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                          std::format( "unknown actor type '{}' (types: {})", InType, Listed ) );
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
        return Script::MakeScriptFailure( Script::EScriptErrorCode::TypeMismatch, "spawn options must be an object" );
    }

    Script::FCallArena Arena;
    LUMEN_EXPECT( Desc, Script::FromValue<FSpawnDesc>( Descriptor, Arena, "Options" ) );
    LUMEN_EXPECT( Spawned, Type.Spawn( Control, Desc, Arguments, Arena ) );

    return Script::MakeObjectValue( FScriptActor{
        .World          = Handle,
        .Id             = Spawned,
        .ActorTypeToken = Type.TypeToken,
        .Messages       = Type.Messages(),
    } );
}

/* */

Lumen::Script::TScriptResult<void> Lumen::FScriptWorld::DestroyActor ( const FScriptActor &InActor ) noexcept
{
    LUMEN_TRY( CheckControl( InActor ) );
    LUMEN_TRY( Control.DestroyActor( InActor.Id ) );
    return {};
}

/* */

Lumen::Script::TScriptResult<void> Lumen::FScriptWorld::AttachMesh ( const FScriptActor &InActor,
                                                                     const FMeshAttachment &InMesh ) noexcept
{
    LUMEN_TRY( CheckControl( InActor ) );
    LUMEN_TRY( Control.AttachMesh( InActor.Id, InMesh ) );
    return {};
}

/* */

Lumen::Script::TScriptResult<void> Lumen::FScriptWorld::DetachMesh ( const FScriptActor &InActor ) noexcept
{
    LUMEN_TRY( CheckControl( InActor ) );
    LUMEN_TRY( Control.DetachMesh( InActor.Id ) );
    return {};
}

/* */

Lumen::Bool Lumen::FScriptWorld::IsValid () const noexcept
{
    return Handle.IsValid();
}

/* */

Lumen::UInt64 Lumen::FScriptWorld::GetWorldId () const noexcept
{
    return Handle.GetWorldId();
}

/* */

Lumen::Script::TScriptResult<void> Lumen::FScriptWorld::Close () noexcept
{
    if ( not Owner )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::PermissionDenied, "only the owner of a world closes it" );
    }
    Owner->Reset();
    return {};
}

/**
 * Private
 */

Lumen::Script::TScriptResult<void> Lumen::FScriptWorld::CheckControl () const noexcept
{
    if ( not Control.IsValid() )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable,
                                          "this needs an open world the script controls (World.Create or World.Find)" );
    }
    return {};
}

/* */

Lumen::Script::TScriptResult<void> Lumen::FScriptWorld::CheckControl ( const FScriptActor &InActor ) const noexcept
{
    LUMEN_TRY( CheckControl() );
    if ( InActor.GetWorldId() != Control.GetWorldId() )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments, "this actor belongs to another world" );
    }
    return {};
}
