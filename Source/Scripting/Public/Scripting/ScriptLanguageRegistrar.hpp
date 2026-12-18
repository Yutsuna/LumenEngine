/**
 * @file ScriptLanguageRegistrar.hpp
 * @brief How a language plugin makes its language available.
 * @details Included only by the plugins that implement a language.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineModule.hpp>

#include <Errors/RuntimeError.hpp>

#include <Scripting/ScriptLanguage.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FScriptLanguageRegistrar
     * @brief Registers the language of one module, typically from OnStartImpl.
     * @details The module keeps the language alive until it stops, which also releases the registration. A name or an
     *          extension another language already holds is refused, naming the holder.
     */
    class FScriptLanguageRegistrar final
    {
    public:

        explicit FScriptLanguageRegistrar ( Runtime::FEngineModule::FProviderScope InScope ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void> Register ( IScriptLanguage &InLanguage ) noexcept;

    private:

        Runtime::FEngineModule::FProviderScope Scope;
    };

} // namespace Scripting

} // namespace Lumen
