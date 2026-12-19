/**
 * @file ScriptContextFactory.cpp
 * @brief Planning and creating script contexts.
 */

#include <ScriptContextFactory.hpp>

#include <Filesystem/Path.hpp>

#include <format>

/**
 * Public
 */

Lumen::Script::TScriptResult<Lumen::TUniquePtr<Lumen::Scripting::IScriptContext>>
Lumen::Scripting::FScriptContextPlan::Create () const noexcept
{
    LUMEN_EXPECT( Context, Language.CreateContext( Desc ) );
    LUMEN_TRY( Context->InstallApi( Api ) );
    return std::move( Context );
}

/* */

Lumen::Scripting::FScriptContextFactory::FScriptContextFactory ( Filesystem::IFileSystem &InFileSystem,
                                                                 FScriptLanguageCatalog &InLanguages,
                                                                 FScriptContextSettings InSettings ) noexcept
    : FileSystem( InFileSystem ), Languages( InLanguages ), Settings( std::move( InSettings ) )
{
    /* */
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FScriptContextPlan>
Lumen::Scripting::FScriptContextFactory::Plan ( const FStringView InLanguage,
                                                const FStringView InName,
                                                TVector<FString> InSearchRoots,
                                                TSharedRef<FScriptApi> InApi ) const noexcept
{
    IScriptLanguage *const Language = Languages.FindByName( InLanguage );
    if ( Language == nullptr )
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::Unavailable,
            std::format( "no script language named '{}' is registered: Lumen.Scripting.ListLanguages lists them.", InLanguage ) );
    }

    if ( not Settings.StdLibraryDirectory.empty() and
         FileSystem.DirectoryExists( Filesystem::FPath( Settings.StdLibraryDirectory ) ) )
    {
        InSearchRoots.push_back( Settings.StdLibraryDirectory );
    }
    return FScriptContextPlan{ .Language = *Language,
                               .Desc     = { .Name              = FString( InName ),
                                             .SearchRoots       = std::move( InSearchRoots ),
                                             .FileSystem        = &FileSystem,
                                             .Output            = {},
                                             .InstructionBudget = Settings.InstructionBudget,
                                             .MemoryBudgetBytes = static_cast<USize>( Settings.MemoryBudgetBytes ) },
                               .Api      = std::move( InApi ) };
}
