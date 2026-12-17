/**
 * @file ActorTypeRegistrar.inl
 * @brief Typed registration.
 */

#pragma once

#include <Actors/ActorTypeRegistrar.hpp>

/**
 * Public
 */

inline Lumen::Runtime::FActorTypeRegistrar::FActorTypeRegistrar ( FEngineModule::FProviderScope InScope ) noexcept
    : Scope( InScope )
{
    /* */
}

/* */

template <typename TActorType, Lumen::Meta::CReflected TArguments>
Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FActorTypeRegistrar::Register ( const FStringView InName ) noexcept
{
    LUMEN_TRY(
        Scope.Register( Topics::World::RegisterActorType,
                        FActorTypeRegistration{ .Name = InName, .Type = &Internal::TActorTypeOf<TActorType, TArguments>::Value },
                        Topics::World::UnregisterOwner, EBusTopicNeed::Required, nullptr ) );
    return {};
}
