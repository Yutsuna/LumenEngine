/**
 * @file ActorTypeRegistrar.hpp
 * @brief How a module makes its actor types spawnable by name.
 * @details Included only by the modules that register something.
 */

#pragma once

#include <Actors/ActorType.hpp>

#include <Engine/EngineModule.hpp>
#include <Errors/RuntimeError.hpp>

#include <String/StringView.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @class FActorTypeRegistrar
     * @brief Registers the actor types of one module, typically from OnStartImpl.
     * @details Names compare case-insensitively; a name already held by another type is refused.
     *          Released when the module stops or rolls back.
     */
    class FActorTypeRegistrar final
    {
    public:

        explicit FActorTypeRegistrar ( FEngineModule::FProviderScope InScope ) noexcept;

        /**
         * @brief Makes TActorType spawnable as InName.
         * @tparam TArguments Reflected aggregate the actor is constructed with, if it takes one.
         */
        template <typename TActorType, Meta::CReflected TArguments = FNoActorArguments>
        [[nodiscard]] TRuntimeResult<void> Register ( FStringView InName ) noexcept;

    private:

        FEngineModule::FProviderScope Scope;
    };

} // namespace Runtime

} // namespace Lumen

#include "Inline/ActorTypeRegistrar.inl"
