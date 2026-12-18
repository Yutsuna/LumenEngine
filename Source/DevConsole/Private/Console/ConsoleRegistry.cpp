/**
 * @file ConsoleRegistry.cpp
 * @brief Console variable and command registry.
 */

#include <Console/ConsoleRegistry.hpp>

#include <Algo/ForEach.hpp>

#include <Script/ScriptValue.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief Entries of one name never merge: each registration is its owner's own state. */
inline constexpr auto NeverShared = [] ( const Lumen::FStringView, const auto &, const auto & ) noexcept
{
    return false;
};

/* */

inline Lumen::TUnexpected<Lumen::Runtime::FRuntimeError> Refuse ( Lumen::FString InMessage ) noexcept
{
    return Lumen::Runtime::RuntimeFailure( Lumen::Runtime::ERuntimeStage::Init, Lumen::Runtime::ERuntimeErrorCode::WiringError,
                                           std::move( InMessage ) );
}

/* */

inline Lumen::FString Describe ( const Lumen::FStringView InKind, const Lumen::Runtime::FOwnedCollision &InCollision ) noexcept
{
    return std::format( "console {} '{}' is already registered by '{}'", InKind, InCollision.Name, InCollision.Owner );
}

/* */

/** @brief FConsoleCommand::Execute of a script command: its context is the function itself. */
Lumen::Script::TScriptResult<Lumen::Script::FValue> CallScript ( void *const InContext,
                                                                 const Lumen::TSpan<const Lumen::FString> InArguments ) noexcept
{
    Lumen::TVector<Lumen::Script::FValue> Arguments;
    Lumen::Algo::ForEach( InArguments, [&Arguments] ( const Lumen::FString &InArgument ) noexcept
    {
        Arguments.push_back( Lumen::Script::ParseLiteral( InArgument ) );
    } );
    LUMEN_EXPECT( Answer, static_cast<Lumen::Script::ICallable *>( InContext )->Call( Arguments ) );

    /** NOTE: A function that returns nothing prints nothing, not `null`. */
    return Answer.Kind == Lumen::Parser::EValueKind::Null ? Lumen::Script::FValue::MakeString( {} ) : std::move( Answer );
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::TRuntimeResult<void>
Lumen::DevConsole::FConsoleRegistry::RegisterVariable ( const FStringView InOwner,
                                                        const FConsoleVariableRegistration &InRegistration ) noexcept
{
    if ( InRegistration.Name.empty() or InRegistration.Get == nullptr )
    {
        return Refuse( "A console variable requires a name and a getter." );
    }
    if ( Commands.Find( InRegistration.Name ) != nullptr )
    {
        return Refuse( std::format( "console variable '{}' has the name of a command", InRegistration.Name ) );
    }

    FConsoleVariable Entry{
        .Help       = FString( InRegistration.Help ),
        .TypeName   = FString( InRegistration.TypeName ),
        .Flags      = InRegistration.Flags,
        .Context    = InRegistration.Context,
        .Get        = InRegistration.Get,
        .Set        = InRegistration.Set,
        .ListValues = InRegistration.ListValues,
    };
    const auto Registered = Variables.Register( InRegistration.Name, InOwner, std::move( Entry ), NeverShared );
    if ( not Registered )
    {
        return Refuse( Describe( "variable", Registered.Error() ) );
    }
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::DevConsole::FConsoleRegistry::RegisterCommand ( const FStringView InOwner,
                                                       const FConsoleCommandRegistration &InRegistration ) noexcept
{
    return AddCommand( InOwner, InRegistration.Name,
                       FConsoleCommand{ .Help      = FString( InRegistration.Help ),
                                        .Usage     = InRegistration.Usage,
                                        .Flags     = InRegistration.Flags,
                                        .Context   = InRegistration.Context,
                                        .Execute   = InRegistration.Execute,
                                        .GetPrompt = InRegistration.GetPrompt,
                                        .Complete  = InRegistration.Complete,
                                        .Script    = {} } );
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::DevConsole::FConsoleRegistry::RegisterScriptCommand ( const FStringView InOwner,
                                                             const FConsoleScriptCommand &InCommand ) noexcept
{
    return AddCommand( InOwner, InCommand.Name,
                       FConsoleCommand{ .Help    = InCommand.Help,
                                        .Usage   = {},
                                        .Context = InCommand.Run.Get(),
                                        .Execute = InCommand.Run ? &CallScript : nullptr,
                                        .Script  = InCommand.Run } );
}

/* */

void Lumen::DevConsole::FConsoleRegistry::ReleaseOwner ( const FStringView InOwner ) noexcept
{
    Variables.ReleaseOwner( InOwner );
    Commands.ReleaseOwner( InOwner );
}

/* */

Lumen::DevConsole::FConsoleVariable *Lumen::DevConsole::FConsoleRegistry::FindVariable ( const FStringView InName ) noexcept
{
    return Variables.Find( InName );
}

/* */

Lumen::DevConsole::FConsoleCommand *Lumen::DevConsole::FConsoleRegistry::FindCommand ( const FStringView InName ) noexcept
{
    return Commands.Find( InName );
}

/* */

Lumen::DevConsole::FConsoleRegistry::FDispatchScope Lumen::DevConsole::FConsoleRegistry::BeginDispatch () noexcept
{
    return FDispatchScope{ .Variables = Variables.BeginDispatch(), .Commands = Commands.BeginDispatch() };
}

/* */

void Lumen::DevConsole::FConsoleRegistry::Clear () noexcept
{
    Variables.Clear();
    Commands.Clear();
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::DevConsole::FConsoleRegistry::AddCommand ( const FStringView InOwner,
                                                                                       const FStringView InName,
                                                                                       FConsoleCommand InCommand ) noexcept
{
    if ( InName.empty() or InCommand.Execute == nullptr )
    {
        return Refuse( "A console command requires a name and a handler." );
    }
    if ( Variables.Find( InName ) != nullptr )
    {
        return Refuse( std::format( "console command '{}' has the name of a variable", InName ) );
    }
    const auto Registered = Commands.Register( InName, InOwner, std::move( InCommand ), NeverShared );
    if ( not Registered )
    {
        return Refuse( Describe( "command", Registered.Error() ) );
    }
    return {};
}
