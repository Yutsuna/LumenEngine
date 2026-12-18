/**
 * @file ScriptLanguageRegistrar.cpp
 * @brief Registration of a language with the scripting provider.
 */

#include <Scripting/ScriptLanguageRegistrar.hpp>

#include <Scripting/ScriptingService.hpp>

/**
 * Public
 */

Lumen::Scripting::FScriptLanguageRegistrar::FScriptLanguageRegistrar ( Runtime::FEngineModule::FProviderScope InScope ) noexcept
    : Scope( InScope )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Scripting::FScriptLanguageRegistrar::Register ( IScriptLanguage &InLanguage ) noexcept
{
    LUMEN_TRY( Scope.Register( Topics::Scripting::RegisterLanguage, FScriptLanguageRegistration{ .Language = &InLanguage },
                               Topics::Scripting::UnregisterOwner, Runtime::EBusTopicNeed::Required, nullptr ) );
    return {};
}
