/**
 * @file ActorTypes.inl
 * @brief Inline implementation of actor types.
 */

#pragma once

#include <Actor/ActorTypes.hpp>

/**
 * FActorId
 */

constexpr Lumen::UInt32 Lumen::ActorIdSlotIndex ( const FActorId InId ) noexcept
{
    return static_cast<UInt32>( InId & 0xFFFFFFFFULL );
}

/* */

constexpr Lumen::UInt32 Lumen::ActorIdGeneration ( const FActorId InId ) noexcept
{
    return static_cast<UInt32>( InId >> 32 );
}

/* */

constexpr Lumen::FActorId Lumen::MakeActorId ( const UInt32 InSlotIndex, const UInt32 InGeneration ) noexcept
{
    return ( static_cast<FActorId>( InGeneration ) << 32 ) | static_cast<FActorId>( InSlotIndex );
}

/**
 * Actor Body
 */

#define LUMEN_ACTOR_BODY( ActorClassName )                                                                                       \
                                                                                                                                 \
public:                                                                                                                          \
                                                                                                                                 \
    [[nodiscard]] inline ::Lumen::USize GetTypeID() const noexcept override                                                      \
    {                                                                                                                            \
        return ::Lumen::Internal::TActorTypeRegistry<ActorClassName>::ID;                                                        \
    }
