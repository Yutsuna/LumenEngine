/**
 * @file ConsoleRegistrar.hpp
 * @brief How a module exposes variables and commands to the console.
 * @details Included only by the modules that register something.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <Meta/Reflection.hpp>

#include <Script/ScriptMarshal.hpp>

#include <Services/ConsoleService.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @struct FConsoleNoArguments
     * @brief Arguments of a command that takes none: still a reflected type, as the registrar requires.
     */
    struct FConsoleNoArguments final
    {
        /* */
    };

    /**
     * @class FConsoleRegistrar
     * @brief Registers the variables and commands of one module, typically from OnStartImpl.
     * @details Without a console provider every registration succeeds with no effect. A refusal
     *          (collision) is returned. Everything is released when the module stops or rolls back.
     */
    class FConsoleRegistrar final
    {
    public:

        explicit FConsoleRegistrar ( FEngineModule::FProviderScope InScope ) noexcept;

        /** @brief Exposes a value, marshaled through Script. */
        template <Script::CMarshalable TValue, typename TSelf>
        [[nodiscard]] TRuntimeResult<void>
        Variable ( FStringView InName,
                   FStringView InHelp,
                   TSelf *InSelf,
                   TValue ( TSelf::*InGetter )() const noexcept,
                   Script::TScriptResult<void> ( TSelf::*InSetter )( const TValue &InValue ) noexcept,
                   EConsoleFlags InFlags = EConsoleFlags::None ) noexcept;

        /** @brief Read-only overload of Variable. */
        template <Script::CMarshalable TValue, typename TSelf>
        [[nodiscard]] TRuntimeResult<void> Variable ( FStringView InName,
                                                      FStringView InHelp,
                                                      TSelf *InSelf,
                                                      TValue ( TSelf::*InGetter )() const noexcept,
                                                      EConsoleFlags InFlags = EConsoleFlags::None ) noexcept;

        /** @brief Exposes a command whose arguments are the fields of the reflected TArguments. */
        template <Meta::CReflected TArguments, typename TSelf>
        [[nodiscard]] TRuntimeResult<void>
        Command ( FStringView InName,
                  FStringView InHelp,
                  TSelf *InSelf,
                  Script::TScriptResult<FString> ( TSelf::*InHandler )( const TArguments &InArguments ) noexcept,
                  EConsoleFlags InFlags = EConsoleFlags::None ) noexcept;

        /**
         * @brief Exposes a command that takes the rest of the line as written (a script chunk), with an input mode.
         * @details InHandler receives the text after the command name, trimmed on the left; it is empty when the
         *          command is typed alone, which enters the mode: every following line is the text of this command,
         *          shown with InPrompt, until `.exit`. InComplete adds the completions of the text (may be null).
         */
        template <typename TSelf>
        [[nodiscard]] TRuntimeResult<void>
        RawCommand ( FStringView InName,
                     FStringView InHelp,
                     TSelf *InSelf,
                     Script::TScriptResult<Script::FValue> ( TSelf::*InHandler )( FStringView InText ) noexcept,
                     FString ( TSelf::*InPrompt )() const noexcept,
                     void ( TSelf::*InComplete )( FStringView InText, TVector<FString> &OutCompletions ) const noexcept,
                     EConsoleFlags InFlags = EConsoleFlags::None ) noexcept;

    private:

        FEngineModule::FProviderScope Scope;
    };

} // namespace Runtime

} // namespace Lumen

#include "Inline/ConsoleRegistrar.inl"
