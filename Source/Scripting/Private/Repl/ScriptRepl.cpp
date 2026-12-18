/**
 * @file ScriptRepl.cpp
 * @brief The target of the console's script lines.
 */

#include <Repl/ScriptRepl.hpp>

#include <Filesystem/Path.hpp>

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
                                             Filesystem::IFileSystem &InFileSystem,
                                             FScriptLanguageCatalog &InLanguages,
                                             FModManager &InMods,
                                             FScriptReplSettings InSettings ) noexcept
    : Bus( InBus ), FileSystem( InFileSystem ), Languages( InLanguages ), Mods( InMods ), Settings( std::move( InSettings ) ),
      ConsoleApi( MakeShared<FScriptApi>( InBus, ConsoleContextName, FScriptPermissions::AllowEverything() ) )
{
    /* */
}

/* */

Lumen::Scripting::FModExecuteResult Lumen::Scripting::FScriptRepl::Run ( const FModExecuteRequest &InRequest ) noexcept
{
    if ( not InRequest.Mod.empty() or not Mods.GetAttached().Name.empty() )
    {
        return Mods.Execute( InRequest );
    }

    LUMEN_EXPECT( Context, GetConsoleContext() );
    Script::TScriptResult<TVector<Script::FValue>> Values = InRequest.bAsExpression
                                                                ? Context->Evaluate( InRequest.Source, InRequest.ChunkName )
                                                                : Context->Execute( InRequest.Source, InRequest.ChunkName );
    LUMEN_EXPECT( Results, std::move( Values ) );
    return FModExecuteReply{ .Values = std::move( Results ) };
}

/* */

Lumen::FString Lumen::Scripting::FScriptRepl::GetTargetLanguage () const noexcept
{
    const FAttachedMod Attached = Mods.GetAttached();
    return Attached.Name.empty() ? Settings.Language : Attached.Language;
}

/* */

Lumen::FString Lumen::Scripting::FScriptRepl::GetPrompt () const noexcept
{
    const FAttachedMod Attached = Mods.GetAttached();
    const FString Language =
        ToLower( Attached.Name.empty() ? FStringView( Settings.Language ) : FStringView( Attached.Language ) );
    return Attached.Name.empty() ? std::format( "{}>", Language ) : std::format( "{}:{}>", Attached.Name, Language );
}

/* */

Lumen::TSharedPtr<const Lumen::Scripting::FScriptApi> Lumen::Scripting::FScriptRepl::GetTargetApi () const noexcept
{
    if ( not Mods.GetAttached().Name.empty() )
    {
        return Mods.GetAttachedApi();
    }
    return TSharedPtr<const FScriptApi>( ConsoleApi );
}

/* */

void Lumen::Scripting::FScriptRepl::Shutdown () noexcept
{
    ConsoleContext.Reset();
}

/**
 * Private
 */

Lumen::Script::TScriptResult<Lumen::Scripting::IScriptContext *> Lumen::Scripting::FScriptRepl::GetConsoleContext () noexcept
{
    if ( ConsoleContext )
    {
        return ConsoleContext.Get();
    }

    IScriptLanguage *const Language = Languages.FindByName( Settings.Language );
    if ( Language == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable,
                                          std::format( "no script language named '{}' is registered.", Settings.Language ) );
    }

    FScriptContextDesc Desc;
    Desc.Name       = FString( ConsoleContextName );
    Desc.FileSystem = &FileSystem;
    if ( not Settings.StdLibraryDirectory.empty() and
         FileSystem.DirectoryExists( Filesystem::FPath( Settings.StdLibraryDirectory ) ) )
    {
        Desc.SearchRoots.push_back( Settings.StdLibraryDirectory );
    }
    Desc.InstructionBudget = Settings.InstructionBudget;
    Desc.MemoryBudgetBytes = static_cast<USize>( Settings.MemoryBudgetBytes );

    LUMEN_EXPECT( Context, Language->CreateContext( Desc ) );
    LUMEN_TRY( Context->InstallApi( ConsoleApi ) );
    ConsoleContext = std::move( Context );
    return ConsoleContext.Get();
}
