/**
 * @file ActorType.inl
 * @brief Typed spawn behind FActorType.
 */

#pragma once

#include <Actors/ActorType.hpp>

/**
 * Public
 */

template <typename TActorType, Lumen::Meta::CReflected TArguments>
Lumen::Script::TScriptResult<Lumen::FActorId>
Lumen::Runtime::Internal::TActorTypeOf<TActorType, TArguments>::Spawn ( const FWorldControl &InWorld,
                                                                        const FSpawnDesc &InDesc,
                                                                        const Script::FValue &InArguments,
                                                                        Script::FCallArena &InArena ) noexcept
{
    LUMEN_EXPECT( Arguments, ReadPayload<TArguments>( InArguments, InArena ) );

    const auto Spawned = [&] () noexcept
    {
        if constexpr ( Concepts::CSameAs<TArguments, FNoActorArguments> )
        {
            return InWorld.Spawn<TActorType>( InDesc );
        }
        else
        {
            return InWorld.Spawn<TActorType>( InDesc, Arguments );
        }
    }();
    if ( not Spawned )
    {
        return MakeUnexpected( ToScriptError( Spawned.Error() ) );
    }
    return Spawned->GetId();
}

/* */

template <typename TActorType, Lumen::Meta::CReflected TArguments>
inline const Lumen::Runtime::Internal::FActorType Lumen::Runtime::Internal::TActorTypeOf<TActorType, TArguments>::Value = {
    .TypeToken       = FHash::TypeHash<TActorType>(),
    .Messages        = &Lumen::GetActorMessageBindings<TActorType>,
    .Spawn           = &TActorTypeOf::Spawn,
    .ArgumentsSchema = &Script::DescribeType<TArguments>,
};
