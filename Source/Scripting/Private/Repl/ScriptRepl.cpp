/**
 * @file ScriptRepl.cpp
 * @brief The target of the console's script lines.
 */

#include <Repl/ScriptRepl.hpp>

#include <Scripting/ScriptPermissions.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief The name the console's context gives its chunks and its output. */
inline constexpr Lumen::FStringView ConsoleContextName = "Console";

} // namespace

/**
 * Public
 */

Lumen::Scripting::FScriptRepl::FScriptRepl ( Runtime::FEngineBus &InBus,
                                             const FScriptContextFactory &InContexts,
                                             FModManager &InMods,
                                             FString InLanguage ) noexcept
    : Contexts( InContexts ), Mods( InMods ), Language( std::move( InLanguage ) ),
      ConsoleApi( MakeShared<FScriptApi>( InBus, ConsoleContextName, FScriptPermissions::AllowEverything() ) )
{
    /* */
}

/* */

Lumen::Scripting::FModExecuteResult Lumen::Scripting::FScriptRepl::Run ( const FModExecuteRequest &InRequest ) noexcept
{
    LUMEN_EXPECT( Target, FindTarget( InRequest.Mod ) );
    LUMEN_EXPECT( Values, InRequest.bAsExpression ? Target->Evaluate( InRequest.Source, InRequest.ChunkName )
                                                  : Target->Execute( InRequest.Source, InRequest.ChunkName ) );
    return FModExecuteReply{ .Values = std::move( Values ) };
}

/* */

Lumen::FString Lumen::Scripting::FScriptRepl::GetTargetLanguage () const noexcept
{
    const FModEntry *const Attached = Mods.GetAttachment().Get();
    return Attached != nullptr ? Attached->Descriptor.Language : Language;
}

/* */

Lumen::FString Lumen::Scripting::FScriptRepl::GetPrompt () const noexcept
{
    const FModEntry *const Attached = Mods.GetAttachment().Get();
    const FString Prompt            = ToLower( GetTargetLanguage() ) + ">";
    return Attached != nullptr ? std::format( "{}:{}", Attached->Descriptor.Name, Prompt ) : Prompt;
}

/* */

Lumen::TSharedPtr<const Lumen::Scripting::FScriptApi> Lumen::Scripting::FScriptRepl::GetTargetApi () const noexcept
{
    const FModEntry *const Attached = Mods.GetAttachment().Get();
    if ( Attached == nullptr )
    {
        return TSharedPtr<const FScriptApi>( ConsoleApi );
    }
    return Attached->Instance ? TSharedPtr<const FScriptApi>( Attached->Instance->Plan.Api ) : TSharedPtr<const FScriptApi>();
}

/* */

void Lumen::Scripting::FScriptRepl::Shutdown () noexcept
{
    if ( ConsoleContext )
    {
        ConsoleApi->ReleaseRegistrations();
        ConsoleContext.Reset();
    }
}

/**
 * Private
 */

Lumen::Script::TScriptResult<Lumen::Scripting::IScriptContext *>
Lumen::Scripting::FScriptRepl::FindTarget ( const FStringView InMod ) noexcept
{
    if ( not InMod.empty() )
    {
        LUMEN_EXPECT( Mod, Mods.GetCatalog().Require( InMod ) );
        return Mod->RequireContext();
    }
    if ( const FModEntry *const Attached = Mods.GetAttachment().Get() )
    {
        return Attached->RequireContext();
    }
    return GetConsoleContext();
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::IScriptContext *> Lumen::Scripting::FScriptRepl::GetConsoleContext () noexcept
{
    if ( not ConsoleContext )
    {
        LUMEN_EXPECT( Plan, Contexts.Plan( Language, ConsoleContextName, {}, ConsoleApi ) );
        LUMEN_EXPECT_INTO( ConsoleContext, Plan.Create() );
    }
    return ConsoleContext.Get();
}
