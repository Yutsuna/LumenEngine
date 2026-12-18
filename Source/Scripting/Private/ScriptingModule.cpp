/**
 * @file ScriptingModule.cpp
 * @brief The scripting provider.
 */

#include <ScriptingModule.hpp>

#include <Console/ConsoleRegistrar.hpp>

#include <Engine/EnginePlugin.hpp>

#include <Logging/Logger.hpp>

#include <String/StringUtils.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogScripting, "Scripting" );

/**
 * Public
 */

Lumen::Scripting::FScriptingModule::FScriptingModule ( Runtime::FEngineBus &InBus,
                                                       const Runtime::FEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus ), Settings( ReadSettings( InConfig, GetName(), ConfigStatus ) ), ConsoleCommands( InBus, Languages )
{
    /* */
}

/**
 * Private
 */

Lumen::Scripting::FScriptingConfig Lumen::Scripting::FScriptingModule::ReadSettings (
    const Runtime::FEngineConfig &InConfig, const FStringView InPlugin, Runtime::TRuntimeResult<void> &OutStatus ) noexcept
{
    FScriptingConfig Settings;
    OutStatus = Runtime::ReadPluginConfig( InConfig, InPlugin, Settings );
    return Settings;
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Scripting::FScriptingModule::OnStartImpl () noexcept
{
    LUMEN_TRY( ConfigStatus );
    if ( not Settings.bEnabled )
    {
        LUMEN_LOG_DISPLAY( LogScripting, "Scripting is disabled (Scripting.bEnabled)." );
        return {};
    }

    Advertise( Topics::Scripting::UnregisterOwner );
    Subscribe( Topics::Scripting::UnregisterOwner, this, &FScriptingModule::OnUnregisterOwner );
    Respond( Topics::Scripting::RegisterLanguage, this, &FScriptingModule::OnRegisterLanguage );
    Respond( Topics::Scripting::FindLanguage, this, &FScriptingModule::OnFindLanguage );

    Runtime::FConsoleRegistrar Console{ GetProviderScope() };
    LUMEN_TRY( ConsoleCommands.Register( Console ) );

    LUMEN_LOG_DISPLAY( LogScripting, "Scripting ready." );
    return {};
}

/* */

void Lumen::Scripting::FScriptingModule::OnStopImpl () noexcept
{
    Languages.Clear();
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Scripting::FScriptingModule::OnRegisterLanguage ( const Runtime::FBusRequestContext &InContext,
                                                         const FScriptLanguageRegistration &InRegistration ) noexcept
{
    if ( InRegistration.Language == nullptr ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        "A script language registration needs a language." );
    }
    if ( InContext.Caller.empty() ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        "A script language is registered by a module, not by a caller-less request." );
    }

    LUMEN_TRY( Languages.Register( *InRegistration.Language, InContext.Caller ) );
    LUMEN_LOG_DISPLAY( LogScripting, "Language '{}' registered by '{}'.", InRegistration.Language->GetName(), InContext.Caller );
    return {};
}

/* */

Lumen::Scripting::FScriptLanguageResult
Lumen::Scripting::FScriptingModule::OnFindLanguage ( const Runtime::FBusRequestContext & /** InContext */,
                                                     const FScriptLanguageQuery &InQuery ) noexcept
{
    if ( InQuery.Name.empty() and InQuery.Extension.empty() ) [[unlikely]]
    {
        return MakeUnexpected( Runtime::FRuntimeError{ .Stage   = Runtime::ERuntimeStage::Init,
                                                       .Code    = Runtime::ERuntimeErrorCode::InvalidDesc,
                                                       .Message = "A language is found by its name or its file extension." } );
    }

    IScriptLanguage *const Language =
        InQuery.Name.empty() ? Languages.FindByExtension( InQuery.Extension ) : Languages.FindByName( InQuery.Name );
    if ( Language == nullptr )
    {
        return MakeUnexpected(
            Runtime::FRuntimeError{ .Stage   = Runtime::ERuntimeStage::Init,
                                    .Code    = Runtime::ERuntimeErrorCode::ServiceUnavailable,
                                    .Message = std::format( "No script language is registered for {} '{}'.",
                                                            InQuery.Name.empty() ? "the extension" : "the name",
                                                            InQuery.Name.empty() ? InQuery.Extension : InQuery.Name ) } );
    }
    return FScriptLanguageRef{ .Language = Language };
}

/* */

void Lumen::Scripting::FScriptingModule::OnUnregisterOwner ( const FServiceOwnerRelease &InRelease ) noexcept
{
    Languages.ReleaseOwner( InRelease.Owner );
}

/**
 * Registration
 */

LUMEN_REGISTER_ENGINE_PLUGIN( Lumen::Scripting::FScriptingModule )
