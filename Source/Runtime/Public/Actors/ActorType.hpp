/**
 * @file ActorType.hpp
 * @brief The run-time description of an actor type: how to spawn it and what it listens to.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Meta/Reflection.hpp>

#include <Script/ScriptSchema.hpp>

#include <Services/WorldService.hpp>

namespace Lumen
{

/**
 * @struct FNoActorArguments
 * @brief The arguments of an actor type that takes none.
 */
struct FNoActorArguments final
{
};

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FActorType
         * @brief Type-erased actor type, in static storage.
         */
        struct FActorType final
        {
            UInt64 TypeToken                                           = 0ULL;
            TSpan<const FActorMessageBinding> ( *Messages )() noexcept = nullptr;

            Script::TScriptResult<FActorId> ( *Spawn )( const FWorldControl &InWorld,
                                                        const FSpawnDesc &InDesc,
                                                        const Script::FValue &InArguments,
                                                        Script::FCallArena &InArena ) noexcept = nullptr;

            Script::FValue ( *ArgumentsSchema )() noexcept = nullptr;
        };

        /**
         * @struct TActorTypeOf
         * @brief The FActorType of TActorType; TArguments, when not empty, is its constructor argument.
         */
        template <typename TActorType, Meta::CReflected TArguments> struct TActorTypeOf
        {
            [[nodiscard]] static Script::TScriptResult<FActorId> Spawn ( const FWorldControl &InWorld,
                                                                         const FSpawnDesc &InDesc,
                                                                         const Script::FValue &InArguments,
                                                                         Script::FCallArena &InArena ) noexcept;

            static const FActorType Value;
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

#include "Inline/ActorType.inl"
