/**
 * @file ScriptLanguageCatalog.cpp
 * @brief Language registrations.
 */

#include <ScriptLanguageCatalog.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

[[nodiscard]] Lumen::Bool HasExtension ( const Lumen::Scripting::IScriptLanguage &InLanguage,
                                         const Lumen::FStringView InExtension ) noexcept
{
    for ( const Lumen::FStringView Extension : InLanguage.GetExtensions() )
    {
        if ( Lumen::EqualsIgnoreCase( Extension, InExtension ) )
        {
            return true;
        }
    }
    return false;
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::Scripting::FScriptLanguageCatalog::Register ( IScriptLanguage &InLanguage,
                                                                                          const FStringView InOwner ) noexcept
{
    const FStringView Name = InLanguage.GetName();
    if ( Name.empty() ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        "A script language needs a name." );
    }
    for ( const FStringView Extension : InLanguage.GetExtensions() )
    {
        if ( Extension.size() < 2U or Extension.front() != '.' ) [[unlikely]]
        {
            return Runtime::RuntimeFailure(
                Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                std::format( "Script language '{}': the extension '{}' must start with a dot and name a type.", Name,
                             Extension ) );
        }
    }

    /**
     * INFO: An extension is searched among the other languages only: a language with the same name is judged by the
     *       registry, which also tells whether it is the same object being shared.
     */
    FString ExtensionHolder;
    FString ExtensionClash;
    Languages.ForEach( [&] ( const FStringView InName, IScriptLanguage *const InHolder ) noexcept
    {
        if ( not ExtensionHolder.empty() or EqualsIgnoreCase( InName, Name ) )
        {
            return;
        }
        for ( const FStringView Extension : InLanguage.GetExtensions() )
        {
            if ( HasExtension( *InHolder, Extension ) )
            {
                ExtensionHolder = InName;
                ExtensionClash  = Extension;
                return;
            }
        }
    } );
    if ( not ExtensionHolder.empty() ) [[unlikely]]
    {
        return Runtime::RuntimeFailure(
            Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
            std::format( "Script language '{}': the extension '{}' already belongs to the language '{}'.", Name, ExtensionClash,
                         ExtensionHolder ) );
    }

    IScriptLanguage *Entry = &InLanguage;
    const auto Registered  = Languages.Register(
        Name, InOwner, std::move( Entry ),
        [] ( const FStringView, IScriptLanguage *const InStored, IScriptLanguage *const InNew ) noexcept -> Bool
    {
        return InStored == InNew;
    } );
    if ( not Registered ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        std::format( "The script language '{}' is already registered by '{}' for another "
                                                     "implementation.",
                                                     Registered.Error().Name, Registered.Error().Owner ) );
    }
    return {};
}

/* */

void Lumen::Scripting::FScriptLanguageCatalog::ReleaseOwner ( const FStringView InOwner ) noexcept
{
    Languages.ReleaseOwner( InOwner );
}

/* */

void Lumen::Scripting::FScriptLanguageCatalog::Clear () noexcept
{
    Languages.Clear();
}

/* */

Lumen::Scripting::IScriptLanguage *Lumen::Scripting::FScriptLanguageCatalog::FindByName ( const FStringView InName ) noexcept
{
    IScriptLanguage **const Found = Languages.Find( InName );
    return Found != nullptr ? *Found : nullptr;
}

/* */

Lumen::Scripting::IScriptLanguage *
Lumen::Scripting::FScriptLanguageCatalog::FindByExtension ( const FStringView InExtension ) noexcept
{
    IScriptLanguage *Language = nullptr;
    Languages.ForEach( [&] ( const FStringView, IScriptLanguage *const InCandidate ) noexcept
    {
        if ( Language == nullptr and HasExtension( *InCandidate, InExtension ) )
        {
            Language = InCandidate;
        }
    } );
    return Language;
}

/* */

Lumen::TVector<Lumen::Scripting::IScriptLanguage *> Lumen::Scripting::FScriptLanguageCatalog::List () noexcept
{
    TVector<IScriptLanguage *> Listed;
    Languages.ForEach( [&Listed] ( const FStringView, IScriptLanguage *const InLanguage ) noexcept
    {
        Listed.push_back( InLanguage );
    } );
    return Listed;
}
