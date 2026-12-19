/**
 * @file ScriptRepl.cpp
 * @brief The target of the console's script lines.
 */

#include <Repl/ScriptRepl.hpp>

#include <Algo/ForEach.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Scripting/ScriptPermissions.hpp>

#include <Services/ConsoleService.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

inline constexpr Lumen::FStringView ConsoleContextName = "Console";
inline constexpr Lumen::FStringView ApiRoot            = "Lumen";

/* */

/** @brief The identifier path (`Lumen.Rend`) the text ends with; empty when it ends with anything else. */
Lumen::FStringView TrailingPath ( const Lumen::FStringView InText ) noexcept
{
    Lumen::USize Start         = InText.size();
    const auto IsPathCharacter = [] ( const Lumen::AnsiChar InCharacter ) noexcept -> Lumen::Bool
    {
        return Lumen::IsAlphaNumeric( InCharacter ) or InCharacter == '_' or InCharacter == '.';
    };
    while ( Start > 0ULL and IsPathCharacter( InText[Start - 1ULL] ) )
    {
        --Start;
    }
    return InText.substr( Start );
}

} // namespace

/**
 * Public
 */

Lumen::Scripting::FScriptRepl::FScriptRepl ( Runtime::FEngineBus &InBus,
                                             Filesystem::IFileSystem &InFileSystem,
                                             FScriptLanguageCatalog &InLanguages,
                                             const FScriptContextFactory &InContexts,
                                             FModManager &InMods,
                                             FString InLanguage ) noexcept
    : Bus( InBus ), FileSystem( InFileSystem ), Languages( InLanguages ), Contexts( InContexts ), Mods( InMods ),
      Language( std::move( InLanguage ) ),
      ConsoleApi( MakeShared<FScriptApi>( InBus, ConsoleContextName, FScriptPermissions::AllowEverything() ) )
{
    /* */
}

/* */

Lumen::Scripting::FScriptExecuteResult Lumen::Scripting::FScriptRepl::Run ( const FScriptExecuteRequest &InRequest ) noexcept
{
    if ( Depth >= MaxDepth ) [[unlikely]]
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Rejected,
                                          std::format( "script executions nest more than {} levels deep", MaxDepth ) );
    }

    LUMEN_EXPECT( Target, FindTarget( InRequest.Mod ) );
    ++Depth;
    auto Values = InRequest.bAsExpression ? Target->Evaluate( InRequest.Source, InRequest.ChunkName )
                                          : Target->Execute( InRequest.Source, InRequest.ChunkName );
    --Depth;
    LUMEN_TRY( Values );
    return FScriptExecuteReply{ .Values = std::move( *Values ) };
}

/* */

Lumen::Scripting::FScriptExecuteResult Lumen::Scripting::FScriptRepl::RunFile ( const FScriptRunFileRequest &InRequest ) noexcept
{
    if ( InRequest.File.empty() )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments, "Scripting.RunFile needs a script file." );
    }

    const Filesystem::FPath File( InRequest.File );
    if ( not File.HasExtension() )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments,
                                          std::format( "'{}' has no extension: it says which language reads the file.", File ) );
    }
    const IScriptLanguage *const FileLanguage = Languages.FindByExtension( FString( "." ) + FString( File.GetExtension() ) );
    if ( FileLanguage == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                          std::format( "no registered language reads the extension of '{}'.", File ) );
    }

    LUMEN_EXPECT( TargetLanguage, GetLanguage( InRequest.Mod ) );
    if ( not EqualsIgnoreCase( FileLanguage->GetName(), TargetLanguage ) )
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::Rejected,
            std::format( "'{}' is {} script and the target runs {}.", File, FileLanguage->GetName(), TargetLanguage ) );
    }

    auto Source = Filesystem::FFile::ReadAllText( FileSystem, File );
    if ( not Source )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Unavailable, std::format( "'{}' cannot be read.", File ) );
    }

    return Run( FScriptExecuteRequest{
        .Mod = InRequest.Mod, .Source = std::move( *Source ), .ChunkName = File.ToString(), .bAsExpression = false } );
}

/* */

Lumen::TVector<Lumen::FString> Lumen::Scripting::FScriptRepl::Complete ( const FStringView InText ) const noexcept
{
    TVector<FString> Completions;
    const FStringView Path                 = TrailingPath( InText );
    const TSharedPtr<const FScriptApi> Api = GetTargetApi();
    if ( Path.empty() or not Api )
    {
        return Completions;
    }
    const FString Before( InText.substr( 0ULL, InText.size() - Path.size() ) );

    if ( Path.find( '.' ) == FStringView::npos )
    {
        if ( ApiRoot.size() > Path.size() and StartsWithIgnoreCase( ApiRoot, Path ) )
        {
            Completions.push_back( Before + FString( ApiRoot ) );
        }
        return Completions;
    }
    if ( not StartsWithIgnoreCase( Path, ApiRoot ) or Path.size() == ApiRoot.size() or Path[ApiRoot.size()] != '.' )
    {
        return Completions;
    }

    const FStringView Member = Path.substr( ApiRoot.size() + 1ULL );
    const USize Dot          = Member.find( '.' );
    if ( Dot == FStringView::npos )
    {
        Algo::ForEach( Api->ListNamespaces(), [&] ( const FString &InNamespace )
        {
            if ( StartsWithIgnoreCase( InNamespace, Member ) )
            {
                Completions.push_back( Before + FString( ApiRoot ) + "." + InNamespace );
            }
        } );
        return Completions;
    }

    const FStringView Namespace = Member.substr( 0ULL, Dot );
    const FStringView Partial   = Member.substr( Dot + 1ULL );
    Algo::ForEach( Api->List(), [&] ( const FScriptApiEntry &InEntry )
    {
        if ( EqualsIgnoreCase( InEntry.Namespace, Namespace ) and StartsWithIgnoreCase( InEntry.Member, Partial ) )
        {
            Completions.push_back( Before + FString( ApiRoot ) + "." + InEntry.Namespace + "." + InEntry.Member );
        }
    } );
    return Completions;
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

Lumen::Script::TScriptResult<Lumen::FString> Lumen::Scripting::FScriptRepl::GetLanguage ( const FStringView InMod ) const noexcept
{
    if ( InMod.empty() )
    {
        return GetTargetLanguage();
    }

    const FModEntry *const Mod = Mods.GetCatalog().Find( InMod );
    if ( Mod == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName, std::format( "no mod named '{}'.", InMod ) );
    }
    return Mod->Descriptor.Language;
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::IScriptContext *> Lumen::Scripting::FScriptRepl::GetConsoleContext () noexcept
{
    if ( not ConsoleContext )
    {
        LUMEN_EXPECT( Plan, Contexts.Plan( Language, ConsoleContextName, {}, ConsoleApi ) );
        Plan.Desc.Output = [this] ( const FStringView InText )
        {
            Bus.Publish( Topics::Console::Output,
                         FConsoleOutputLine{ .Kind = EConsoleLineKind::Result, .Text = FString( InText ) } );
        };
        LUMEN_EXPECT_INTO( ConsoleContext, Plan.Create() );
    }
    return ConsoleContext.Get();
}
