/**
 * @file ScriptApi.cpp
 * @brief The script API view of the bus.
 */

#include <Scripting/ScriptApi.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>
#include <Algo/Sort.hpp>

#include <Meta/Reflection.hpp>

#include <Services/ServiceOwner.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief Splits a topic name at its first dot; a name without one is its own member, under no namespace. */
Lumen::Scripting::FScriptApiEntry MakeEntry ( const Lumen::FStringView InName,
                                              const Lumen::Runtime::FBusScriptCodec *const InCodec ) noexcept
{
    const Lumen::USize Dot = InName.find( '.' );
    Lumen::Scripting::FScriptApiEntry Entry;
    Entry.QualifiedName = Lumen::FString( InName );
    Entry.Namespace     = Dot == Lumen::FStringView::npos ? Lumen::FString{} : Lumen::FString( InName.substr( 0U, Dot ) );
    Entry.Member = Dot == Lumen::FStringView::npos ? Lumen::FString( InName ) : Lumen::FString( InName.substr( Dot + 1U ) );
    Entry.Codec  = InCodec;
    return Entry;
}

} // namespace

/**
 * Public
 */

Lumen::Scripting::FScriptApi::FScriptApi ( Runtime::FEngineBus &InBus,
                                           const FStringView InCaller,
                                           FScriptPermissions InPermissions ) noexcept
    : Bus( &InBus ), Caller( InCaller ), Permissions( std::move( InPermissions ) )
{
    /* */
}

/* */

Lumen::FStringView Lumen::Scripting::FScriptApi::GetCaller () const noexcept
{
    return Caller;
}

/* */

const Lumen::Scripting::FScriptPermissions &Lumen::Scripting::FScriptApi::GetPermissions () const noexcept
{
    return Permissions;
}

/* */

void Lumen::Scripting::FScriptApi::Grant ( FString InPattern ) noexcept
{
    Permissions.Allow.push_back( std::move( InPattern ) );
}

/* */

Lumen::TVector<Lumen::FString> Lumen::Scripting::FScriptApi::ListNamespaces () const noexcept
{
    TVector<FString> Namespaces;
    for ( const FScriptApiEntry &Entry : List() )
    {
        if ( not Entry.Namespace.empty() and ( Namespaces.empty() or Namespaces.back() != Entry.Namespace ) )
        {
            Namespaces.push_back( Entry.Namespace );
        }
    }
    return Namespaces; /** NOTE: List is sorted by name, so the namespaces come out grouped and in order. */
}

/* */

Lumen::Bool Lumen::Scripting::FScriptApi::HasNamespace ( const FStringView InNamespace ) const noexcept
{
    return not InNamespace.empty() and
           Algo::AnyOf( Bus->ListScriptTopics(), [InNamespace] ( const Runtime::FBusScriptTopic &InTopic ) noexcept -> Bool
    {
        return MakeEntry( InTopic.Name, InTopic.Codec ).Namespace == InNamespace;
    } );
}

/* */

Lumen::TVector<Lumen::Scripting::FScriptApiEntry>
Lumen::Scripting::FScriptApi::List ( const FStringView InNamespace ) const noexcept
{
    TVector<FScriptApiEntry> Entries;
    for ( const Runtime::FBusScriptTopic &Topic : Bus->ListScriptTopics() )
    {
        if ( not Permissions.IsAllowed( Topic.Name ) )
        {
            continue;
        }
        FScriptApiEntry Entry = MakeEntry( Topic.Name, Topic.Codec );
        if ( InNamespace.empty() or Entry.Namespace == InNamespace )
        {
            Entries.push_back( std::move( Entry ) );
        }
    }
    Algo::Sort( Entries, [] ( const FScriptApiEntry &InLeft, const FScriptApiEntry &InRight ) noexcept -> Bool
    {
        return InLeft.QualifiedName < InRight.QualifiedName;
    } );
    return Entries;
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FScriptApiEntry>
Lumen::Scripting::FScriptApi::Find ( const FStringView InQualifiedName ) const noexcept
{
    /**
     * INFO: The one place permissions are enforced: Call, Subscribe and Describe all come through here, and the
     *       check precedes the lookup so a refusal says nothing about what exists.
     */
    LUMEN_TRY( Permissions.Require( InQualifiedName ) );

    const Runtime::FBusScriptCodec *const Codec = Bus->FindScriptTopic( InQualifiedName );
    if ( Codec == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                          std::format( "no scriptable topic is called '{}'", InQualifiedName ) );
    }
    return MakeEntry( InQualifiedName, Codec );
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue> Lumen::Scripting::FScriptApi::Call (
    const FStringView InQualifiedName, const Script::FValue &InPayload, Script::FCallArena &InArena ) const noexcept
{
    LUMEN_EXPECT( Entry, Find( InQualifiedName ) );

    switch ( Entry.Codec->Contract )
    {
    case Runtime::EBusContract::Request:
        return Entry.Codec->Request( *Bus, Entry.QualifiedName, Runtime::FBusRequestContext{ .Caller = Caller }, InPayload,
                                     InArena );
    case Runtime::EBusContract::Command:
        LUMEN_TRY( Entry.Codec->Send( *Bus, Entry.QualifiedName, InPayload, InArena ) );
        return Script::FValue::MakeNull();
    case Runtime::EBusContract::Event:
        break;
    }
    return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments,
                                      std::format( "'{}' is an event: subscribe to it instead of calling it", InQualifiedName ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::Runtime::FScriptSubscription>
Lumen::Scripting::FScriptApi::Subscribe ( const FStringView InQualifiedName,
                                          TSharedPtr<Script::ICallable> InCallback ) const noexcept
{
    LUMEN_EXPECT( Entry, Find( InQualifiedName ) );

    if ( Entry.Codec->Contract != Runtime::EBusContract::Event or Entry.Codec->Subscribe == nullptr )
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::InvalidArguments,
            std::format( "'{}' is a {}: it is called, not observed", InQualifiedName, Meta::EnumName( Entry.Codec->Contract ) ) );
    }
    return Entry.Codec->Subscribe( *Bus, Entry.QualifiedName, Caller, std::move( InCallback ) );
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Scripting::FScriptApi::Describe ( const FStringView InQualifiedName ) const noexcept
{
    LUMEN_EXPECT( Entry, Find( InQualifiedName ) );

    if ( Entry.Codec->Schema == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable,
                                          std::format( "'{}' has no schema", InQualifiedName ) );
    }
    return Entry.Codec->Schema();
}

/* */

void Lumen::Scripting::FScriptApi::ReleaseRegistrations () const noexcept
{
    const FServiceOwnerRelease Release{ .Owner = Caller };
    Algo::ForEach( Bus->ListScriptTopics(),
                   [] ( const Runtime::FBusScriptTopic &InTopic ) noexcept -> Bool
    {
        return InTopic.Codec->Contract == Runtime::EBusContract::Command and
               InTopic.Codec->PayloadType == Meta::TypeName<FServiceOwnerRelease>();
    }, [this, &Release] ( const Runtime::FBusScriptTopic &InTopic ) noexcept
    {
        Bus->Send( Runtime::TBusCommandTopic<FServiceOwnerRelease>{ .Name = InTopic.Name }, Release );
    } );
}
