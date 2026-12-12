/**
 * @file EnvironmentService.inl
 * @brief Inline identities of the environment service: weak-ref conversion, clock resolution and the id hash.
 */

#pragma once

#include <Services/EnvironmentService.hpp>

/**
 * Public
 */

/**
 * FEnvironmentId
 */

constexpr Lumen::FEnvironmentId::FEnvironmentId ( const UInt64 InValue ) noexcept : Value( InValue )
{
    /* */
}

/* */

constexpr Lumen::Bool Lumen::FEnvironmentId::IsValid () const noexcept
{
    return Value != 0ULL;
}

/* */

constexpr Lumen::UInt64 Lumen::FEnvironmentId::GetValue () const noexcept
{
    return Value;
}

/**
 * FEnvironmentRef
 */

inline Lumen::FEnvironmentRef::FEnvironmentRef ( const FEnvironmentHandle &InHandle ) noexcept : Id( InHandle.GetId() )
{
    /* */
}

/* */

inline Lumen::Bool Lumen::FEnvironmentRef::IsValid () const noexcept
{
    return Id.IsValid();
}

/**
 * FTimeOfDayDesc
 */

inline Lumen::HAL::FTimeOfDay Lumen::FTimeOfDayDesc::ResolveClock () const noexcept
{
    return HAL::FTimeOfDay::FromDuration( Clock );
}

/* */

inline Lumen::USize std::hash<Lumen::FEnvironmentId>::operator()( const Lumen::FEnvironmentId &InId ) const noexcept
{
    /**
     * INFO: Multiplicative mix: monotonic ids would otherwise cluster in bucket order.
     */
    return static_cast<Lumen::USize>( InId.GetValue() * 0x9E3779B97F4A7C15ULL );
}
